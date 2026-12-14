#include "models.h"
#include "downloader.h"
#include "gta.h"
#include "protocol.h"
#include "util.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sx::models {

namespace {

using namespace sx::gta;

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
    RwTexDictionary* dict = nullptr;
    int attempts = 0;
    bool loggedWait = false;
};

std::unordered_map<int, Replacement> g_replacements;
std::unordered_set<int> g_autoRhdModels;
uint32_t g_lastTick = 0;

bool ModelInUse(int model) {
    void* mi = ModelInfo(model);
    return mi && Field<int16_t>(mi, kMiRefCount) > 0;
}

int EnsureTxdSlot(int model) {
    char name[24];
    std::snprintf(name, sizeof(name), "sx_%d", model);
    int slot = api.FindTxdSlot(name);
    if (slot == -1) slot = AddTxdSlot(name);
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
    if (!std::memcmp(data.data(), "COLL", 4) && api.LoadCol1) api.LoadCol1(body, col, name);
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

void DeleteRwObject(Kind kind, void* mi, bool atomic) {
    if (atomic) api.AtomicDeleteRwObject(mi);
    else if (kind == Kind::Vehicle && api.VehicleDeleteRwObject) api.VehicleDeleteRwObject(mi);
    else if (kind == Kind::Ped && api.PedDeleteRwObject) api.PedDeleteRwObject(mi);
    else api.ClumpDeleteRwObject(mi);
}

void SetVehicleClump(void* mi, RpClump* clump, void* col) {
    auto& flags = Field<uint16_t>(mi, kMiFlags);
    uint16_t streamed = flags & kMiColStreamedWithModel;
    if (!col) flags &= static_cast<uint16_t>(~kMiColStreamedWithModel);
    DeleteRwObject(Kind::Vehicle, mi, false);
    if (col) {
        if (api.SetColModel) {
            api.SetColModel(mi, col, true);
        } else {
            Field<void*>(mi, kMiColModel) = col;
            flags |= kMiOwnsColModel;
        }
    }
    flags |= streamed;
    api.VehicleSetClump(mi, clump);
}

void SetClump(Kind kind, void* mi, RpClump* clump) {
    switch (kind) {
    case Kind::Vehicle: api.VehicleSetClump(mi, clump); break;
    case Kind::Ped: api.PedSetClump(mi, clump); break;
    case Kind::Weapon: api.WeaponSetClump(mi, clump); break;
    default: api.ClumpSetClump(mi, clump); break;
    }
}

bool Apply(Replacement& r) {
    void* mi = ModelInfo(r.model);
    if (!mi) {
        Log("model %d: no model info", r.model);
        return false;
    }
    Log("model %d: loading original model", r.model);
    if (!LoadOriginal(r.model)) {
        Log("model %d: original model did not load", r.model);
        return false;
    }

    auto* rw = Field<unsigned char*>(mi, kMiRwObject);
    bool atomic = r.kind == Kind::Object && rw && rw[0] == kRpAtomicType;

    if (!r.dict) {
        Log("model %d: reading txd", r.model);
        r.dict = ReadTexDictionary(dl::PathOf(r.txd));
        if (!r.dict) {
            Log("txd load failed: %s", r.txd.c_str());
            return false;
        }
    }

    Log("model %d: reading dff", r.model);
    bool vehicle = r.kind == Kind::Vehicle;
    bool takeCol = vehicle && (Field<uint16_t>(mi, kMiFlags) & kMiColStreamedWithModel);
    void* dffCol = nullptr;
    RpClump* clump = ReadClumpWithTextures(dl::PathOf(r.dff), r.dict, vehicle, takeCol ? &dffCol : nullptr);
    Log("model %d: dff read %s%s", r.model, clump ? "ok" : "failed", dffCol ? ", with its own collision" : "");
    if (!clump) {
        Log("dff load failed: %s", r.dff.c_str());
        return false;
    }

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
        Log("dff load failed: %s (no atomic)", r.dff.c_str());
        return false;
    }

    Log("model %d: setting clump", r.model);
    if (vehicle) {
        SetVehicleClump(mi, clump, dffCol);
        if (Vec3* seat = VehicleFrontSeatDummy(mi)) {
            if (seat->x < -0.05f) {
                g_autoRhdModels.insert(r.model);
                // Keep positive X so GetPositionToOpenCarDoor computes outer door offsets properly.
                seat->x = std::abs(seat->x);
            } else {
                g_autoRhdModels.erase(r.model);
            }
        }
    } else {
        DeleteRwObject(r.kind, mi, atomic);
        if (atomic) api.AtomicSetAtomic(mi, single);
        else SetClump(r.kind, mi, clump);
    }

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
        api.RemoveModel(r.model);
    }
    if (r.dict && api.TexDictDestroy) api.TexDictDestroy(r.dict);
    r.dict = nullptr;
    r.applied = false;
    g_autoRhdModels.erase(r.model);
}

void Reset() {
    g_autoRhdModels.clear();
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

RpClump* ReadClump(const std::string& path, bool vehicle) {
    return ReadClumpWithTextures(path, nullptr, vehicle);
}

bool LoadOriginal(int model) {
    void* mi = ModelInfo(model);
    if (!mi) return false;
    if (Field<void*>(mi, kMiRwObject)) return true;
    api.RequestModel(model, kGameRequired | kKeepInMemory);
    api.LoadAllRequestedModels(false);
    return Field<void*>(mi, kMiRwObject) != nullptr;
}

bool IsModelAutoRHD(int model) {
    return g_autoRhdModels.count(model) != 0;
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
        r.attempts = 0;
        r.loggedWait = false;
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
        } else if (!r.applied && r.assetsReady) {
            if (ModelInUse(r.model)) {
                if (!r.loggedWait) {
                    r.loggedWait = true;
                    Log("model %d waiting, still in use (refs %d)", r.model, Field<int16_t>(ModelInfo(r.model), kMiRefCount));
                }
            } else {
                static bool copied = false;
                if (!copied && (copied = true)) DumpLibraryOnce("libGTASA.so");
                Log("model %d: applying %s / %s", r.model, r.dff.c_str(), r.txd.c_str());
                if (!Apply(r) && ++r.attempts >= 3) {
                    r.assetsReady = false;
                    Log("model %d: giving up after %d attempts", r.model, r.attempts);
                }
                break;
            }
        }
        ++it;
    }
}

}
