#include "variants.h"
#include "downloader.h"
#include "models.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "util.h"

#include "plugin.h"
#include "CModelInfo.h"
#include "CStreaming.h"
#include "CTxdStore.h"
#include "CVehicle.h"
#include "CVehicleModelInfo.h"
#include "CPed.h"

#include "safetyhook.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sx::variants {

constexpr size_t kBlockBegin = 0x5C;
constexpr size_t kBlockEnd = 0x2B0;
constexpr size_t kColoursBegin = 0x2D2;
constexpr size_t kColoursEnd = 0x2D6;

struct Fields {
    void* rw = nullptr;
    void* plate = nullptr;
    uint8_t block[kBlockEnd - kBlockBegin] = {};
    uint8_t colours[kColoursEnd - kColoursBegin] = {};
};

struct Variant {
    std::string name;
    int base = -1;
    std::string dff;
    std::string txd;
    bool assetsReady = false;
    bool built = false;
    bool failed = false;
    bool autoRhd = false;
    int txdSlot = -1;
    int swapDepth = 0;
    Fields fields;
};

namespace {

constexpr uintptr_t kSetupRender = 0x6D64F0;
constexpr uintptr_t kResetAfterRender = 0x6D0E20;
constexpr uintptr_t kAddWeaponModel = 0x5E5ED0;
constexpr size_t kWeaponInfoSize = 0x28;
constexpr size_t kInfoSize = 0x308;
constexpr size_t kRwOffset = 0x1C;
constexpr size_t kPlateOffset = 0x24;

std::vector<std::unique_ptr<Variant>> g_store;
std::unordered_map<std::string, Variant*> g_byName;
std::unordered_map<RpGeometry*, Variant*> g_byGeometry;
std::unordered_set<int> g_bases;
std::unordered_map<int, std::string> g_vehicleVariant;
Variant* g_creating = nullptr;
DWORD g_lastTick = 0;
int g_slotCounter = 0;

struct WeaponVariant {
    std::string name;
    int model = -1;
    std::string dff;
    std::string txd;
    bool assetsReady = false;
    bool built = false;
    bool failed = false;
    int txdSlot = -1;
    void* rw = nullptr;
};

std::vector<std::unique_ptr<WeaponVariant>> g_weaponStore;
std::unordered_map<std::string, WeaponVariant*> g_weaponByName;
std::map<int, std::map<int, std::string>> g_playerWeapon;

SafetyHookInline g_setupRenderHook;
SafetyHookInline g_resetRenderHook;
SafetyHookInline g_addWeaponHook;

template <typename T>
T& At(void* base, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

void Capture(CVehicleModelInfo* mi, Fields& f) {
    auto* b = reinterpret_cast<uint8_t*>(mi);
    f.rw = At<void*>(mi, kRwOffset);
    f.plate = At<void*>(mi, kPlateOffset);
    std::memcpy(f.block, b + kBlockBegin, sizeof(f.block));
    std::memcpy(f.colours, b + kColoursBegin, sizeof(f.colours));
}

void Exchange(CVehicleModelInfo* mi, Fields& f) {
    auto* b = reinterpret_cast<uint8_t*>(mi);
    std::swap(At<void*>(mi, kRwOffset), f.rw);
    std::swap(At<void*>(mi, kPlateOffset), f.plate);
    std::swap_ranges(b + kBlockBegin, b + kBlockEnd, f.block);
    std::swap_ranges(b + kColoursBegin, b + kColoursEnd, f.colours);
}

CVehicleModelInfo* VehicleInfo(int model) {
    CBaseModelInfo* mi = model >= 0 ? CModelInfo::GetModelInfo(model) : nullptr;
    return mi && mi->GetModelType() == MODEL_INFO_VEHICLE ? static_cast<CVehicleModelInfo*>(mi) : nullptr;
}

void BeginSwap(Variant* v) {
    if (!v) return;
    if (v->swapDepth == 0) {
        if (CVehicleModelInfo* mi = VehicleInfo(v->base)) Exchange(mi, v->fields);
    }
    ++v->swapDepth;
}

void EndSwap(Variant* v) {
    if (!v || v->swapDepth <= 0) return;
    --v->swapDepth;
    if (v->swapDepth == 0) {
        if (CVehicleModelInfo* mi = VehicleInfo(v->base)) Exchange(mi, v->fields);
    }
}

bool EnsureLoaded(int model) {
    auto& info = CStreaming::ms_aInfoForModel[model];
    info.m_nFlags |= GAME_REQUIRED | KEEP_IN_MEMORY;
    if (info.m_nLoadState == LOADSTATE_LOADED) return true;
    CStreaming::RequestModel(model, GAME_REQUIRED | KEEP_IN_MEMORY);
    CStreaming::LoadAllRequestedModels(false);
    return info.m_nLoadState == LOADSTATE_LOADED;
}

RpAtomic* CollectGeometry(RpAtomic* atomic, void* data) {
    if (RpGeometry* geometry = RpAtomicGetGeometry(atomic)) g_byGeometry[geometry] = static_cast<Variant*>(data);
    return atomic;
}

RpAtomic* FindVariantAtomic(RpAtomic* atomic, void* data) {
    auto it = g_byGeometry.find(RpAtomicGetGeometry(atomic));
    if (it == g_byGeometry.end()) return atomic;
    *static_cast<Variant**>(data) = it->second;
    return nullptr;
}

bool LoadTxdSlot(const std::string& owner, const std::string& txd, int& out) {
    if (out >= 0) return true;
    char name[24];
    std::snprintf(name, sizeof(name), "sxv_%d", ++g_slotCounter);
    int slot = CTxdStore::FindTxdSlot(name);
    if (slot == -1) slot = CTxdStore::AddTxdSlot(name);
    if (slot < 0 || !CTxdStore::LoadTxd(slot, dl::PathOf(txd).c_str())) {
        Log("variant %s txd load failed: %s", owner.c_str(), txd.c_str());
        return false;
    }
    CTxdStore::AddRef(slot);
    out = slot;
    return true;
}

bool Build(Variant& v) {
    CVehicleModelInfo* mi = VehicleInfo(v.base);
    if (!mi || !EnsureLoaded(v.base)) return false;
    if (!LoadTxdSlot(v.name, v.txd, v.txdSlot)) return false;

    uint8_t backup[kInfoSize];
    std::memcpy(backup, mi, kInfoSize);
    mi->m_nTxdIndex = static_cast<short>(v.txdSlot);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(v.txdSlot);
    RpClump* clump = models::ReadClump(dl::PathOf(v.dff), mi, true);
    CTxdStore::PopCurrentTxd();

    if (!clump) {
        std::memcpy(mi, backup, kInfoSize);
        Log("variant %s dff load failed: %s", v.name.c_str(), v.dff.c_str());
        return false;
    }

    static_cast<CClumpModelInfo*>(mi)->SetClump(clump);
    if (mi->m_pVehicleStruct) {
        CVector& seat = mi->m_pVehicleStruct->m_avDummyPos[4];
        if (seat.x < -0.05f) {
            v.autoRhd = true;
            // Keep positive X so GetPositionToOpenCarDoor computes outer door offsets properly.
            seat.x = std::abs(seat.x);
        }
    }
    Capture(mi, v.fields);
    std::memcpy(mi, backup, kInfoSize);

    RpClumpForAllAtomics(clump, CollectGeometry, &v);
    g_bases.insert(v.base);
    v.built = true;
    Log("variant %s built on model %d from %s/%s", v.name.c_str(), v.base, v.dff.c_str(), v.txd.c_str());
    return true;
}

Variant* VariantOf(CVehicle* vehicle) {
    if (!vehicle || g_byGeometry.empty() || !vehicle->m_pRwClump) return nullptr;
    if (!g_bases.contains(vehicle->m_nModelIndex)) return nullptr;
    if (RwObjectGetType(vehicle->m_pRwObject) != rpCLUMP) return nullptr;
    Variant* found = nullptr;
    RpClumpForAllAtomics(vehicle->m_pRwClump, FindVariantAtomic, &found);
    return found;
}

void __fastcall HookSetupRender(CVehicle* self, void*) {
    Variant* v = VariantOf(self);
    BeginSwap(v);
    g_setupRenderHook.thiscall<void>(self);
    EndSwap(v);
}

void __fastcall HookResetAfterRender(CVehicle* self, void*) {
    Variant* v = VariantOf(self);
    BeginSwap(v);
    g_resetRenderHook.thiscall<void>(self);
    EndSwap(v);
}

CBaseModelInfo* WeaponInfo(int model) {
    CBaseModelInfo* mi = model >= 0 ? CModelInfo::GetModelInfo(model) : nullptr;
    return mi && mi->GetModelType() == MODEL_INFO_WEAPON ? mi : nullptr;
}

bool BuildWeapon(WeaponVariant& w) {
    CBaseModelInfo* mi = WeaponInfo(w.model);
    if (!mi || !LoadTxdSlot(w.name, w.txd, w.txdSlot)) return false;

    uint8_t backup[kWeaponInfoSize];
    std::memcpy(backup, mi, kWeaponInfoSize);
    mi->m_nTxdIndex = static_cast<short>(w.txdSlot);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(w.txdSlot);
    RpClump* clump = models::ReadClump(dl::PathOf(w.dff), mi, false);
    CTxdStore::PopCurrentTxd();

    if (!clump) {
        std::memcpy(mi, backup, kWeaponInfoSize);
        Log("weapon variant %s dff load failed: %s", w.name.c_str(), w.dff.c_str());
        return false;
    }

    static_cast<CClumpModelInfo*>(mi)->SetClump(clump);
    w.rw = mi->m_pRwObject;
    std::memcpy(mi, backup, kWeaponInfoSize);
    w.built = true;
    Log("weapon variant %s built on model %d from %s/%s", w.name.c_str(), w.model, w.dff.c_str(), w.txd.c_str());
    return true;
}

WeaponVariant* WeaponVariantOf(CPed* ped, int model) {
    if (!ped || g_playerWeapon.empty()) return nullptr;
    for (auto& [playerId, slots] : g_playerWeapon) {
        auto it = slots.find(model);
        if (it == slots.end() || samp::PlayerPed(playerId) != ped) continue;
        auto wit = g_weaponByName.find(it->second);
        if (wit == g_weaponByName.end() || !wit->second->built || wit->second->model != model) return nullptr;
        return wit->second;
    }
    return nullptr;
}

void __fastcall HookAddWeaponModel(CPed* self, void*, int model) {
    WeaponVariant* w = WeaponVariantOf(self, model);
    CBaseModelInfo* mi = w ? WeaponInfo(model) : nullptr;
    if (!mi || !mi->m_pRwObject) {
        g_addWeaponHook.thiscall<void>(self, model);
        return;
    }
    std::swap(mi->m_pRwObject, *reinterpret_cast<RwObject**>(&w->rw));
    g_addWeaponHook.thiscall<void>(self, model);
    std::swap(mi->m_pRwObject, *reinterpret_cast<RwObject**>(&w->rw));
}

void RefreshPlayerWeapon(int playerId, int model) {
    CPed* ped = samp::PlayerPed(playerId);
    if (!ped || ped->m_nWeaponModelId != model || !ped->m_pWeaponObject) return;
    ped->RemoveWeaponModel(model);
    ped->AddWeaponModel(model);
}

void RefreshWeaponVariant(const WeaponVariant& w) {
    for (auto& [playerId, slots] : g_playerWeapon) {
        auto it = slots.find(w.model);
        if (it != slots.end() && it->second == w.name) RefreshPlayerWeapon(playerId, w.model);
    }
}

void RegisterWeapon(const Args& a) {
    const std::string& name = Arg(a, 0);
    int model = ToInt(Arg(a, 1), -1);
    if (name.empty() || !WeaponInfo(model) || g_weaponByName.contains(name)) return;
    auto w = std::make_unique<WeaponVariant>();
    w->name = name;
    w->model = model;
    w->dff = Arg(a, 2);
    w->txd = Arg(a, 3);
    WeaponVariant* raw = w.get();
    g_weaponStore.push_back(std::move(w));
    g_weaponByName[name] = raw;
    dl::WhenReady({raw->dff, raw->txd}, [raw] { raw->assetsReady = true; });
}

void AssignWeapon(const Args& a) {
    int playerId = ToInt(Arg(a, 0), -1);
    int model = ToInt(Arg(a, 1), -1);
    const std::string& name = Arg(a, 2);
    if (playerId < 0) return;
    if (model < 0) {
        auto it = g_playerWeapon.find(playerId);
        if (it == g_playerWeapon.end()) return;
        auto slots = std::move(it->second);
        g_playerWeapon.erase(it);
        for (auto& [m, n] : slots) RefreshPlayerWeapon(playerId, m);
        return;
    }
    if (name.empty()) {
        auto it = g_playerWeapon.find(playerId);
        if (it == g_playerWeapon.end() || !it->second.erase(model)) return;
        if (it->second.empty()) g_playerWeapon.erase(it);
    } else {
        g_playerWeapon[playerId][model] = name;
    }
    RefreshPlayerWeapon(playerId, model);
    Log("player %d weapon %d skin set to '%s'", playerId, model, name.c_str());
}

void Register(const Args& a) {
    const std::string& name = Arg(a, 0);
    int base = ToInt(Arg(a, 1), -1);
    if (name.empty() || !VehicleInfo(base)) return;
    if (auto it = g_byName.find(name); it != g_byName.end()) {
        Variant* old = it->second;
        if (old->base == base && old->dff == Arg(a, 2) && old->txd == Arg(a, 3)) return;
    }
    auto v = std::make_unique<Variant>();
    v->name = name;
    v->base = base;
    v->dff = Arg(a, 2);
    v->txd = Arg(a, 3);
    Variant* raw = v.get();
    g_store.push_back(std::move(v));
    g_byName[name] = raw;
    dl::WhenReady({raw->dff, raw->txd}, [raw] { raw->assetsReady = true; });
}

void Assign(const Args& a) {
    int vehicleId = ToInt(Arg(a, 0), -1);
    if (vehicleId < 0) return;
    if (Arg(a, 1).empty()) g_vehicleVariant.erase(vehicleId);
    else g_vehicleVariant[vehicleId] = Arg(a, 1);
    Log("vehicle %d variant set to '%s'%s", vehicleId, Arg(a, 1).c_str(), samp::Vehicle(vehicleId) ? " (already spawned)" : "");
}

}

void Init() {
    net::On("vvar", Register);
    net::On("vset", Assign);
    net::On("wvar", RegisterWeapon);
    net::On("wset", AssignWeapon);
    net::OnReset([] {
        g_vehicleVariant.clear();
        g_playerWeapon.clear();
    });
    g_addWeaponHook = safetyhook::create_inline(reinterpret_cast<void*>(kAddWeaponModel), reinterpret_cast<void*>(&HookAddWeaponModel));
    g_setupRenderHook = safetyhook::create_inline(reinterpret_cast<void*>(kSetupRender), reinterpret_cast<void*>(&HookSetupRender));
    g_resetRenderHook = safetyhook::create_inline(reinterpret_cast<void*>(kResetAfterRender), reinterpret_cast<void*>(&HookResetAfterRender));
    Log("variant hooks %s", g_setupRenderHook && g_resetRenderHook && g_addWeaponHook ? "installed" : "failed");
}

void Process() {
    DWORD now = GetTickCount();
    if (now - g_lastTick < 250) return;
    g_lastTick = now;
    for (auto& v : g_store) {
        if (v->built || v->failed || !v->assetsReady) continue;
        v->assetsReady = false;
        if (!Build(*v)) v->failed = true;
    }
    for (auto& w : g_weaponStore) {
        if (w->built || w->failed || !w->assetsReady) continue;
        w->assetsReady = false;
        if (BuildWeapon(*w)) RefreshWeaponVariant(*w);
        else w->failed = true;
    }
}

void BeforeVehicleCreate(int vehicleId, int model) {
    g_creating = nullptr;
    auto it = g_vehicleVariant.find(vehicleId);
    if (it == g_vehicleVariant.end()) return;
    auto vit = g_byName.find(it->second);
    if (vit == g_byName.end()) return;
    Variant* v = vit->second;
    if (!v->built || v->base != model) {
        Log("vehicle %d variant %s skipped (built %d, base %d, model %d)", vehicleId, v->name.c_str(), v->built, v->base, model);
        return;
    }
    if (!EnsureLoaded(model)) return;
    BeginSwap(v);
    g_creating = v;
    Log("vehicle %d created as variant %s", vehicleId, v->name.c_str());
}

void AfterVehicleCreate(int) {
    if (!g_creating) return;
    EndSwap(g_creating);
    g_creating = nullptr;
}

ScopedSwap::ScopedSwap(Variant* v) : variant_(v) {
    BeginSwap(variant_);
}

ScopedSwap::~ScopedSwap() {
    EndSwap(variant_);
}

Variant* ActiveVariant(CVehicle* vehicle) {
    return VariantOf(vehicle);
}

const std::string& VariantName(const Variant* v) {
    static const std::string empty;
    return v ? v->name : empty;
}

bool VariantAutoRHD(const Variant* v) {
    return v && v->autoRhd;
}

}
