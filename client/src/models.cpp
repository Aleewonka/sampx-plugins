#include "models.h"
#include "anim.h"
#include "downloader.h"
#include "protocol.h"
#include "util.h"

#include "plugin.h"
#include "common.h"
#include "CAnimManager.h"
#include "CAnimBlendAssociation.h"
#include "CAtomicModelInfo.h"
#include "CClumpModelInfo.h"
#include "CColModel.h"
#include "CFileLoader.h"
#include "CModelInfo.h"
#include "CObject.h"
#include "CPools.h"
#include "CStreaming.h"
#include "CTimer.h"
#include "CTxdStore.h"
#include "CVehicleModelInfo.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace sx::models {

namespace {

enum class Kind { Ped, Vehicle, Object, Weapon };

struct Replacement {
    Kind kind = Kind::Object;
    int model = -1;
    std::string dff;
    std::string txd;
    std::string col;
    float drawDistance = 0.0f;
    float originalDrawDistance = -1.0f;
    CColModel* originalCol = nullptr;
    bool originalOwnsCol = false;
    bool colReplaced = false;
    bool assetsReady = false;
    bool applied = false;
    bool wantRestore = false;
    short originalTxd = -1;
    int txdSlot = -1;
};

struct ObjectAnim {
    std::string ifp;
    std::string anim;
    bool loop = true;
    std::unordered_set<RpClump*> started;
};

std::unordered_map<int, Replacement> g_replacements;
std::unordered_map<int, ObjectAnim> g_objectAnims;
std::unordered_set<int> g_autoRhdModels;
DWORD g_lastTick = 0;

bool ModelInUse(Kind kind, int model) {
    if (kind == Kind::Ped) {
        auto* pool = CPools::ms_pPedPool;
        for (int i = 0; pool && i < pool->m_nSize; ++i)
            if (auto* p = pool->GetAt(i); p && p->m_nModelIndex == model) return true;
    } else if (kind == Kind::Vehicle) {
        auto* pool = CPools::ms_pVehiclePool;
        for (int i = 0; pool && i < pool->m_nSize; ++i)
            if (auto* v = pool->GetAt(i); v && v->m_nModelIndex == model) return true;
    }
    return false;
}

void RebuildObjects(int model) {
    auto* pool = CPools::ms_pObjectPool;
    for (int i = 0; pool && i < pool->m_nSize; ++i) {
        auto* o = pool->GetAt(i);
        if (!o || o->m_nModelIndex != model || !o->m_pRwObject) continue;
        o->DeleteRwObject();
        o->CreateRwObject();
    }
    if (auto it = g_objectAnims.find(model); it != g_objectAnims.end()) it->second.started.clear();
}

CBaseModelInfo*& LoadingModelInfo() {
    return *reinterpret_cast<CBaseModelInfo**>(0x9689E0);
}

int EnsureTxdSlot(int model) {
    char name[24];
    std::snprintf(name, sizeof(name), "sx_%d", model);
    int slot = CTxdStore::FindTxdSlot(name);
    if (slot == -1) slot = CTxdStore::AddTxdSlot(name);
    return slot;
}

CColModel* LoadColFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (data.size() < 0x20) return nullptr;
    uint32_t size = 0;
    std::memcpy(&size, data.data() + 4, 4);
    if (size < 0x18 || size + 8 > data.size()) return nullptr;
    char name[23] = {};
    std::memcpy(name, data.data() + 8, 22);
    unsigned char* body = data.data() + 0x20;
    uint32_t bodySize = size - 0x18;
    auto* col = new CColModel();
    if (!std::memcmp(data.data(), "COLL", 4)) CFileLoader::LoadCollisionModel(body, *col);
    else if (!std::memcmp(data.data(), "COL2", 4)) CFileLoader::LoadCollisionModelVer2(body, bodySize, *col, name);
    else if (!std::memcmp(data.data(), "COL3", 4)) CFileLoader::LoadCollisionModelVer3(body, bodySize, *col, name);
    else if (!std::memcmp(data.data(), "COL4", 4)) CFileLoader::LoadCollisionModelVer4(body, bodySize, *col, name);
    else {
        delete col;
        return nullptr;
    }
    return col;
}

void ApplyCol(Replacement& r, CBaseModelInfo* mi) {
    if (r.col.empty() || r.colReplaced) return;
    CColModel* col = LoadColFile(dl::PathOf(r.col));
    if (!col) {
        Log("col load failed: %s", r.col.c_str());
        return;
    }
    r.originalCol = mi->m_pColModel;
    r.originalOwnsCol = mi->bDoWeOwnTheColModel;
    mi->m_pColModel = col;
    mi->bDoWeOwnTheColModel = false;
    r.colReplaced = true;
}

void RestoreCol(Replacement& r, CBaseModelInfo* mi) {
    if (!r.colReplaced) return;
    mi->m_pColModel = r.originalCol;
    mi->bDoWeOwnTheColModel = r.originalOwnsCol;
    r.colReplaced = false;
}

std::vector<CPed*> DetachWeapon(int model) {
    std::vector<CPed*> peds;
    auto* pool = CPools::ms_pPedPool;
    for (int i = 0; pool && i < pool->m_nSize; ++i) {
        CPed* p = pool->GetAt(i);
        if (!p || p->m_nWeaponModelId != model) continue;
        p->RemoveWeaponModel(model);
        peds.push_back(p);
    }
    return peds;
}

void AttachWeapon(int model, const std::vector<CPed*>& peds) {
    for (CPed* p : peds) p->AddWeaponModel(model);
}

bool Apply(Replacement& r) {
    CBaseModelInfo* mi = CModelInfo::GetModelInfo(r.model);
    if (!mi) return false;
    eModelInfoType type = mi->GetModelType();
    bool wantClump = r.kind != Kind::Object || type == MODEL_INFO_CLUMP;
    if (r.kind == Kind::Ped && type != MODEL_INFO_PED) return false;
    if (r.kind == Kind::Vehicle && type != MODEL_INFO_VEHICLE) return false;
    if (r.kind == Kind::Weapon && type != MODEL_INFO_WEAPON) return false;
    if (r.kind == Kind::Object && type != MODEL_INFO_ATOMIC && type != MODEL_INFO_CLUMP && type != MODEL_INFO_TIME) return false;

    auto& info = CStreaming::ms_aInfoForModel[r.model];
    info.m_nFlags |= GAME_REQUIRED | KEEP_IN_MEMORY;
    if (info.m_nLoadState != LOADSTATE_LOADED) {
        CStreaming::RequestModel(r.model, GAME_REQUIRED | KEEP_IN_MEMORY);
        CStreaming::LoadAllRequestedModels(false);
        if (info.m_nLoadState != LOADSTATE_LOADED) return false;
    }

    int slot = r.txdSlot >= 0 ? r.txdSlot : EnsureTxdSlot(r.model);
    if (slot < 0) return false;
    if (r.txdSlot < 0) {
        if (!CTxdStore::LoadTxd(slot, dl::PathOf(r.txd).c_str())) {
            Log("txd load failed: %s", r.txd.c_str());
            return false;
        }
        CTxdStore::AddRef(slot);
        r.txdSlot = slot;
    }

    if (r.originalTxd < 0) r.originalTxd = mi->m_nTxdIndex;
    std::vector<CPed*> holders;
    if (r.kind == Kind::Weapon) holders = DetachWeapon(r.model);
    mi->DeleteRwObject();
    mi->m_nTxdIndex = static_cast<short>(slot);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(slot);
    RpClump* clump = ReadClump(dl::PathOf(r.dff), mi, r.kind == Kind::Vehicle);
    CTxdStore::PopCurrentTxd();

    RpAtomic* atomic = nullptr;
    if (clump && !wantClump) {
        if (RpAtomic* first = GetFirstAtomic(clump)) {
            atomic = RpAtomicClone(first);
            RpAtomicSetFrame(atomic, RwFrameCreate());
        }
        RpClumpDestroy(clump);
        clump = nullptr;
    }

    if (!clump && !atomic) {
        Log("dff load failed: %s", r.dff.c_str());
        mi->m_nTxdIndex = r.originalTxd;
        CStreaming::RemoveModel(r.model);
        return false;
    }

    if (wantClump)
        static_cast<CClumpModelInfo*>(mi)->SetClump(clump);
    else
        static_cast<CAtomicModelInfo*>(mi)->SetAtomic(atomic);

    if (r.kind == Kind::Vehicle) {
        auto* vmi = static_cast<CVehicleModelInfo*>(mi);
        if (vmi->m_pVehicleStruct) {
            CVector& seat = vmi->m_pVehicleStruct->m_avDummyPos[4];
            if (seat.x < -0.05f) {
                g_autoRhdModels.insert(r.model);
                // Keep positive X so GetPositionToOpenCarDoor computes outer door offsets properly.
                seat.x = std::abs(seat.x);
            } else {
                g_autoRhdModels.erase(r.model);
            }
        }
    }

    if (r.kind == Kind::Weapon) AttachWeapon(r.model, holders);
    if (r.kind == Kind::Object) ApplyCol(r, mi);
    if (r.drawDistance > 0.0f) {
        if (r.originalDrawDistance < 0.0f) r.originalDrawDistance = mi->m_fDrawDistance;
        mi->m_fDrawDistance = r.drawDistance;
    }
    r.applied = true;
    if (r.kind == Kind::Object) RebuildObjects(r.model);
    Log("model %d replaced with %s/%s (col %s%s)", r.model, r.dff.c_str(), r.txd.c_str(), mi->m_pColModel ? "ok" : "missing", r.colReplaced ? ", custom" : "");
    return true;
}

void Restore(Replacement& r) {
    CBaseModelInfo* mi = CModelInfo::GetModelInfo(r.model);
    auto& info = CStreaming::ms_aInfoForModel[r.model];
    info.m_nFlags &= ~(GAME_REQUIRED | KEEP_IN_MEMORY);
    std::vector<CPed*> holders;
    if (r.kind == Kind::Weapon && r.applied) holders = DetachWeapon(r.model);
    if (mi && r.applied) {
        RestoreCol(r, mi);
        if (r.originalDrawDistance >= 0.0f) mi->m_fDrawDistance = r.originalDrawDistance;
        mi->DeleteRwObject();
        if (r.originalTxd >= 0) mi->m_nTxdIndex = r.originalTxd;
        CStreaming::RemoveModel(r.model);
    }
    if (r.txdSlot >= 0) {
        CTxdStore::RemoveRef(r.txdSlot);
    }
    if (r.kind == Kind::Object) RebuildObjects(r.model);
    if (r.kind == Kind::Weapon && !holders.empty()) {
        CStreaming::RequestModel(r.model, GAME_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        AttachWeapon(r.model, holders);
    }
    r.applied = false;
    r.txdSlot = -1;
    g_autoRhdModels.erase(r.model);
}

void ProcessObjectAnims() {
    if (g_objectAnims.empty()) return;
    auto* pool = CPools::ms_pObjectPool;
    float step = CTimer::ms_fTimeStep / 50.0f;
    for (int i = 0; pool && i < pool->m_nSize; ++i) {
        auto* o = pool->GetAt(i);
        if (!o || !o->m_pRwObject || RwObjectGetType(o->m_pRwObject) != rpCLUMP) continue;
        auto it = g_objectAnims.find(o->m_nModelIndex);
        if (it == g_objectAnims.end()) continue;
        RpClump* clump = o->m_pRwClump;
        auto& oa = it->second;
        if (!oa.started.contains(clump)) {
            CAnimBlendHierarchy* hier = anim::Find(oa.ifp, oa.anim);
            if (!hier) continue;
            RpAnimBlendClumpInit(clump);
            int flags = ANIMATION_STARTED | (oa.loop ? ANIMATION_LOOPED : ANIMATION_FREEZE_LAST_FRAME);
            CAnimManager::BlendAnimation(clump, hier, flags, 1.0f);
            oa.started.insert(clump);
        }
        RpAnimBlendClumpUpdateAnimations(clump, step, true);
    }
}

std::unordered_map<int, unsigned short> g_handlingBackup;

CVehicleModelInfo* VehicleInfo(int model) {
    CBaseModelInfo* mi = model >= 0 ? CModelInfo::GetModelInfo(model) : nullptr;
    return mi && mi->GetModelType() == MODEL_INFO_VEHICLE ? static_cast<CVehicleModelInfo*>(mi) : nullptr;
}

void SetHandling(const Args& a) {
    int model = ToInt(Arg(a, 0), -1);
    CVehicleModelInfo* target = VehicleInfo(model);
    if (!target) return;
    if (!g_handlingBackup.contains(model)) g_handlingBackup[model] = target->m_nHandlingId;
    CVehicleModelInfo* source = VehicleInfo(ToInt(Arg(a, 1), -1));
    target->m_nHandlingId = source ? source->m_nHandlingId : g_handlingBackup[model];
    Log("vehicle %d handling set to %s", model, Arg(a, 1).c_str());
}

void RestoreHandling() {
    for (auto& [model, id] : g_handlingBackup) {
        if (CVehicleModelInfo* mi = VehicleInfo(model)) mi->m_nHandlingId = id;
    }
    g_handlingBackup.clear();
}

void Reset() {
    RestoreHandling();
    for (auto& [id, r] : g_replacements) {
        if (!r.applied) continue;
        if (ModelInUse(r.kind, id)) r.wantRestore = true;
        else Restore(r);
    }
    std::erase_if(g_replacements, [](const auto& kv) { return !kv.second.wantRestore; });
    for (auto& [id, r] : g_replacements) {
        r.assetsReady = false;
    }
    g_objectAnims.clear();
    g_autoRhdModels.clear();
}

Kind ParseKind(const std::string& s) {
    if (s == "ped") return Kind::Ped;
    if (s == "veh") return Kind::Vehicle;
    if (s == "wep") return Kind::Weapon;
    return Kind::Object;
}

}

bool IsModelAutoRHD(int model) {
    return g_autoRhdModels.contains(model);
}

RpClump* ReadClump(const std::string& path, CBaseModelInfo* mi, bool vehicle) {
    RwStream* stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, const_cast<char*>(path.c_str()));
    if (!stream) return nullptr;
    CBaseModelInfo* previous = LoadingModelInfo();
    LoadingModelInfo() = mi;
    if (vehicle) CVehicleModelInfo::UseCommonVehicleTexDicationary();
    RpClump* clump = nullptr;
    if (RwStreamFindChunk(stream, rwID_CLUMP, nullptr, nullptr)) clump = RpClumpStreamRead(stream);
    if (vehicle) CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
    LoadingModelInfo() = previous;
    RwStreamClose(stream, nullptr);
    return clump;
}

void Init() {
    net::On("model", [](const Args& a) {
        int model = ToInt(Arg(a, 1), -1);
        if (model < 0 || model >= 20000) return;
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
        if (ModelInUse(r.kind, model)) {
            r.wantRestore = true;
            return;
        }
        Restore(r);
        g_replacements.erase(it);
        Log("model %d restored", model);
    });
    net::On("objanim", [](const Args& a) {
        int model = ToInt(Arg(a, 0), -1);
        if (model < 0) return;
        auto& oa = g_objectAnims[model];
        oa.ifp = Arg(a, 1);
        oa.anim = Arg(a, 2);
        oa.loop = ToInt(Arg(a, 3), 1) != 0;
        oa.started.clear();
        anim::Require(oa.ifp);
    });
    net::On("vhand", SetHandling);
    net::OnReset(Reset);
}

void Process() {
    ProcessObjectAnims();

    DWORD now = GetTickCount();
    if (now - g_lastTick < 250) return;
    g_lastTick = now;

    for (auto it = g_replacements.begin(); it != g_replacements.end();) {
        auto& r = it->second;
        if (r.wantRestore) {
            if (!ModelInUse(r.kind, r.model)) {
                Restore(r);
                it = g_replacements.erase(it);
                continue;
            }
        } else if (!r.applied && r.assetsReady && !ModelInUse(r.kind, r.model)) {
            r.assetsReady = false;
            Apply(r);
        }
        ++it;
    }
}

}
