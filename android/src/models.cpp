#include "models.h"
#include "downloader.h"
#include "gta.h"
#include "protocol.h"
#include "util.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <unordered_map>
#include <vector>

namespace sx::models {

namespace {

using namespace sx::gta;

constexpr int kRwStreamFile = 2;
constexpr int kRwStreamRead = 1;
constexpr unsigned kRwClumpChunk = 0x10;
constexpr unsigned char kRpAtomicType = 1;
constexpr int kGameRequired = 0x2;
constexpr int kKeepInMemory = 0x8;

enum class Kind { Ped, Vehicle, Object, Weapon };

struct Replacement {
    Kind kind = Kind::Object;
    int model = -1;
    std::string dff;
    std::string txd;
    std::string col;
    float drawDistance = 0.0f;
    float originalDrawDistance = -1.0f;
    void* originalCol = nullptr;
    bool colReplaced = false;
    bool assetsReady = false;
    bool applied = false;
    bool wantRestore = false;
    short originalTxd = -1;
    int txdSlot = -1;
};

std::unordered_map<int, Replacement> g_replacements;
uint32_t g_lastTick = 0;

bool ModelInUse(int model) {
    void* mi = ModelInfo(model);
    return mi && Field<int16_t>(mi, kMiRefCount) > 0;
}

int EnsureTxdSlot(int model) {
    char name[24];
    std::snprintf(name, sizeof(name), "sx_%d", model);
    int slot = api.FindTxdSlot(name);
    if (slot == -1) slot = api.AddTxdSlot(name);
    return slot;
}

void* LoadColFile(const std::string& path) {
    if (!api.ColModelCtor) return nullptr;
    std::ifstream file(path, std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (data.size() < 0x20) return nullptr;
    uint32_t size = 0;
    std::memcpy(&size, data.data() + 4, 4);
    if (size < 0x18 || size + 8 > data.size()) return nullptr;
    char name[23] = {};
    std::memcpy(name, data.data() + 8, 22);
    unsigned char* body = data.data() + 0x20;
    unsigned bodySize = size - 0x18;
    void* col = std::calloc(1, kColModelAlloc);
    api.ColModelCtor(col);
    bool ok = true;
    if (!std::memcmp(data.data(), "COLL", 4) && api.LoadCol1) api.LoadCol1(body, col);
    else if (!std::memcmp(data.data(), "COL2", 4) && api.LoadCol2) api.LoadCol2(body, bodySize, col, name);
    else if (!std::memcmp(data.data(), "COL3", 4) && api.LoadCol3) api.LoadCol3(body, bodySize, col, name);
    else if (!std::memcmp(data.data(), "COL4", 4) && api.LoadCol4) api.LoadCol4(body, bodySize, col, name);
    else ok = false;
    if (!ok) {
        std::free(col);
        return nullptr;
    }
    return col;
}

RpAtomic* FirstAtomicCb(RpAtomic* atomic, void* data) {
    *static_cast<RpAtomic**>(data) = atomic;
    return nullptr;
}

RpClump* ReadClump(const std::string& path, bool vehicle) {
    RwStream* stream = api.RwStreamOpen(kRwStreamFile, kRwStreamRead, path.c_str());
    if (!stream) return nullptr;
    if (vehicle) api.UseCommonVehicleTxd();
    RpClump* clump = nullptr;
    if (api.RwStreamFindChunk(stream, kRwClumpChunk, nullptr, nullptr)) clump = api.RpClumpStreamRead(stream);
    if (vehicle) api.StopCommonVehicleTxd();
    api.RwStreamClose(stream, nullptr);
    return clump;
}

void DeleteRwObject(Kind kind, void* mi, bool atomic) {
    if (atomic) api.AtomicDeleteRwObject(mi);
    else if (kind == Kind::Vehicle && api.VehicleDeleteRwObject) api.VehicleDeleteRwObject(mi);
    else if (kind == Kind::Ped && api.PedDeleteRwObject) api.PedDeleteRwObject(mi);
    else api.ClumpDeleteRwObject(mi);
}

void SetClump(Kind kind, void* mi, RpClump* clump) {
    switch (kind) {
    case Kind::Vehicle: api.VehicleSetClump(mi, clump); break;
    case Kind::Ped: api.PedSetClump(mi, clump); break;
    case Kind::Weapon: api.WeaponSetClump(mi, clump); break;
    default: api.ClumpSetClump(mi, clump); break;
    }
}

bool LoadOriginal(int model) {
    void* mi = ModelInfo(model);
    if (!mi) return false;
    if (Field<void*>(mi, kMiRwObject)) return true;
    api.RequestModel(model, kGameRequired | kKeepInMemory);
    api.LoadAllRequestedModels(false);
    return Field<void*>(mi, kMiRwObject) != nullptr;
}

bool Apply(Replacement& r) {
    void* mi = ModelInfo(r.model);
    if (!mi || !LoadOriginal(r.model)) return false;

    auto* rw = Field<unsigned char*>(mi, kMiRwObject);
    bool atomic = r.kind == Kind::Object && rw && rw[0] == kRpAtomicType;

    int slot = r.txdSlot >= 0 ? r.txdSlot : EnsureTxdSlot(r.model);
    if (slot < 0) return false;
    if (r.txdSlot < 0) {
        if (!api.LoadTxd(slot, dl::PathOf(r.txd).c_str())) {
            Log("txd load failed: %s", r.txd.c_str());
            return false;
        }
        api.TxdAddRef(slot);
        r.txdSlot = slot;
    }

    if (r.originalTxd < 0) r.originalTxd = Field<int16_t>(mi, kMiTxdIndex);
    DeleteRwObject(r.kind, mi, atomic);
    Field<int16_t>(mi, kMiTxdIndex) = static_cast<int16_t>(slot);

    api.PushCurrentTxd();
    api.SetCurrentTxd(slot);
    RpClump* clump = ReadClump(dl::PathOf(r.dff), r.kind == Kind::Vehicle);
    api.PopCurrentTxd();

    RpAtomic* single = nullptr;
    if (clump && atomic) {
        RpAtomic* first = nullptr;
        api.RpClumpForAllAtomics(clump, &FirstAtomicCb, &first);
        if (first) {
            single = api.RpAtomicClone(first);
            api.RpAtomicSetFrame(single, api.RwFrameCreate());
        }
        api.RpClumpDestroy(clump);
        clump = nullptr;
    }

    if (!clump && !single) {
        Log("dff load failed: %s", r.dff.c_str());
        Field<int16_t>(mi, kMiTxdIndex) = r.originalTxd;
        api.RemoveModel(r.model);
        return false;
    }

    if (atomic) api.AtomicSetAtomic(mi, single);
    else SetClump(r.kind, mi, clump);

    if (r.kind == Kind::Object && !r.col.empty() && !r.colReplaced) {
        if (void* col = LoadColFile(dl::PathOf(r.col))) {
            r.originalCol = Field<void*>(mi, kMiColModel);
            Field<void*>(mi, kMiColModel) = col;
            r.colReplaced = true;
        } else {
            Log("col load failed: %s", r.col.c_str());
        }
    }
    if (r.drawDistance > 0.0f) {
        if (r.originalDrawDistance < 0.0f) r.originalDrawDistance = Field<float>(mi, kMiDrawDistance);
        Field<float>(mi, kMiDrawDistance) = r.drawDistance;
    }
    r.applied = true;
    Log("model %d replaced with %s/%s%s", r.model, r.dff.c_str(), r.txd.c_str(), r.colReplaced ? " + col" : "");
    return true;
}

void Restore(Replacement& r) {
    void* mi = ModelInfo(r.model);
    if (mi && r.applied) {
        if (r.colReplaced) {
            Field<void*>(mi, kMiColModel) = r.originalCol;
            r.colReplaced = false;
        }
        if (r.originalDrawDistance >= 0.0f) Field<float>(mi, kMiDrawDistance) = r.originalDrawDistance;
        auto* rw = Field<unsigned char*>(mi, kMiRwObject);
        DeleteRwObject(r.kind, mi, rw && rw[0] == kRpAtomicType);
        if (r.originalTxd >= 0) Field<int16_t>(mi, kMiTxdIndex) = r.originalTxd;
        api.RemoveModel(r.model);
    }
    if (r.txdSlot >= 0) api.TxdRemoveRef(r.txdSlot);
    r.applied = false;
    r.txdSlot = -1;
}

void Reset() {
    for (auto& [id, r] : g_replacements) {
        if (!r.applied) continue;
        if (ModelInUse(id)) r.wantRestore = true;
        else Restore(r);
    }
    for (auto it = g_replacements.begin(); it != g_replacements.end();) {
        if (!it->second.wantRestore) it = g_replacements.erase(it);
        else ++it;
    }
    for (auto& [id, r] : g_replacements) r.assetsReady = false;
}

Kind ParseKind(const std::string& s) {
    if (s == "ped") return Kind::Ped;
    if (s == "veh") return Kind::Vehicle;
    if (s == "wep") return Kind::Weapon;
    return Kind::Object;
}

}

void Init() {
    net::On("model", [](const Args& a) {
        int model = ToInt(Arg(a, 1), -1);
        if (model < 0 || model >= kMaxModels) return;
        auto& r = g_replacements[model];
        if (r.applied && !r.wantRestore) return;
        r.kind = ParseKind(Arg(a, 0));
        r.model = model;
        r.dff = Arg(a, 2);
        r.txd = Arg(a, 3);
        r.col = Arg(a, 4);
        r.drawDistance = ToFloat(Arg(a, 5), 0.0f);
        r.wantRestore = false;
        r.assetsReady = false;
        std::vector<std::string> files{r.dff, r.txd};
        if (!r.col.empty()) files.push_back(r.col);
        dl::WhenReady(files, [model] {
            if (auto it = g_replacements.find(model); it != g_replacements.end()) it->second.assetsReady = true;
        });
    });
    net::On("unmodel", [](const Args& a) {
        int model = ToInt(Arg(a, 0), -1);
        auto it = g_replacements.find(model);
        if (it == g_replacements.end()) return;
        Replacement& r = it->second;
        if (!r.applied) {
            g_replacements.erase(it);
            return;
        }
        if (ModelInUse(model)) {
            r.wantRestore = true;
            return;
        }
        Restore(r);
        g_replacements.erase(it);
        Log("model %d restored", model);
    });
    net::OnReset(Reset);
}

void Process() {
    uint32_t now = Ticks();
    if (now - g_lastTick < 250) return;
    g_lastTick = now;

    for (auto it = g_replacements.begin(); it != g_replacements.end();) {
        auto& r = it->second;
        if (r.wantRestore) {
            if (!ModelInUse(r.model)) {
                Restore(r);
                it = g_replacements.erase(it);
                continue;
            }
        } else if (!r.applied && r.assetsReady && !ModelInUse(r.model)) {
            r.assetsReady = false;
            Apply(r);
        }
        ++it;
    }
}

}
