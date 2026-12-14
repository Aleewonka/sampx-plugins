#include "variants.h"
#include "aml.h"
#include "downloader.h"
#include "entities.h"
#include "gta.h"
#include "models.h"
#include "protocol.h"
#include "util.h"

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

namespace {

using namespace sx::gta;

constexpr uint8_t kRpClumpType = 2;

struct Variant {
    std::string name;
    int base = -1;
    std::string dff;
    std::string txd;
    bool assetsReady = false;
    bool built = false;
    bool failed = false;
    bool autoRhd = false;
    int swapDepth = 0;
    RwTexDictionary* dict = nullptr;
    std::vector<uint8_t> fields;
};

struct WeaponVariant {
    std::string name;
    int model = -1;
    std::string dff;
    std::string txd;
    bool assetsReady = false;
    bool built = false;
    bool failed = false;
    RwTexDictionary* dict = nullptr;
    void* rw = nullptr;
};

std::vector<std::unique_ptr<Variant>> g_store;
std::unordered_map<std::string, Variant*> g_byName;
std::unordered_map<void*, Variant*> g_byGeometry;
std::unordered_set<int> g_bases;
std::unordered_map<int, std::string> g_vehicleVariant;
std::vector<std::unique_ptr<WeaponVariant>> g_weaponStore;
std::unordered_map<std::string, WeaponVariant*> g_weaponByName;
std::map<int, std::map<int, std::string>> g_playerWeapon;
std::unordered_map<void*, int> g_pedWeapon;
uint32_t g_lastTick = 0;
bool g_rebuild = true;
bool g_lowRender = true;
float g_farDistance = 60.0f;
int g_farCount = 15;
std::unordered_set<int> g_far;

void (*g_origSetupRender)(void*) = nullptr;
void (*g_origResetAfterRender)(void*) = nullptr;
void (*g_origAddWeapon)(void*, int) = nullptr;
void (*g_origRemoveWeapon)(void*, int) = nullptr;

uint8_t* Info(int model) {
    return static_cast<uint8_t*>(ModelInfo(model));
}

void Exchange(int model, std::vector<uint8_t>& fields) {
    uint8_t* mi = Info(model);
    if (!mi || fields.empty()) return;
    std::swap_ranges(mi + kMiRwObject, mi + kMiRwObject + fields.size(), fields.begin());
}

void BeginSwap(Variant* v) {
    if (!v) return;
    if (v->swapDepth == 0) Exchange(v->base, v->fields);
    ++v->swapDepth;
}

void EndSwap(Variant* v) {
    if (!v || v->swapDepth <= 0) return;
    --v->swapDepth;
    if (v->swapDepth == 0) Exchange(v->base, v->fields);
}

bool LoadDict(const std::string& owner, const std::string& txd, RwTexDictionary*& out) {
    if (out) return true;
    out = ReadTexDictionary(dl::PathOf(txd));
    if (!out) Log("variant %s txd load failed: %s", owner.c_str(), txd.c_str());
    return out != nullptr;
}

RpAtomic* CollectGeometry(RpAtomic* atomic, void* data) {
    if (void* g = Field<void*>(atomic, kAtomicGeometry)) g_byGeometry[g] = static_cast<Variant*>(data);
    return atomic;
}

RpAtomic* FindVariantAtomic(RpAtomic* atomic, void* data) {
    auto it = g_byGeometry.find(Field<void*>(atomic, kAtomicGeometry));
    if (it == g_byGeometry.end()) return atomic;
    *static_cast<Variant**>(data) = it->second;
    return nullptr;
}

bool Build(Variant& v) {
    if (!api.SetCurrentTxd) return false;
    size_t size = VehicleInfoSize();
    uint8_t* mi = Info(v.base);
    if (!size || !mi || !models::LoadOriginal(v.base)) return false;
    if (!LoadDict(v.name, v.txd, v.dict)) return false;

    std::vector<uint8_t> backup(mi, mi + size);
    RpClump* clump = ReadClumpWithTextures(dl::PathOf(v.dff), v.dict, true);

    if (!clump) {
        std::memcpy(mi, backup.data(), size);
        Log("variant %s dff load failed: %s", v.name.c_str(), v.dff.c_str());
        return false;
    }

    api.VehicleSetClump(mi, clump);
    if (Vec3* seat = VehicleFrontSeatDummy(mi)) {
        if (seat->x < -0.05f) {
            v.autoRhd = true;
            // Keep positive X so GetPositionToOpenCarDoor computes outer door offsets properly.
            seat->x = std::abs(seat->x);
        }
    }
    v.fields.assign(mi + kMiRwObject, mi + size);
    std::memcpy(mi, backup.data(), size);

    api.RpClumpForAllAtomics(clump, &CollectGeometry, &v);
    g_bases.insert(v.base);
    v.built = true;
    Log("variant %s built on model %d from %s/%s", v.name.c_str(), v.base, v.dff.c_str(), v.txd.c_str());
    return true;
}

Variant* VariantOf(void* vehicle) {
    if (!vehicle || g_byGeometry.empty()) return nullptr;
    if (!g_bases.count(EntityModel(vehicle))) return nullptr;
    auto* rw = static_cast<uint8_t*>(EntityRwObject(vehicle));
    if (!rw || rw[0] != kRpClumpType) return nullptr;
    Variant* found = nullptr;
    api.RpClumpForAllAtomics(reinterpret_cast<RpClump*>(rw), &FindVariantAtomic, &found);
    return found;
}

void HookSetupRender(void* self) {
    Variant* v = VariantOf(self);
    BeginSwap(v);
    g_origSetupRender(self);
    EndSwap(v);
}

void HookResetAfterRender(void* self) {
    Variant* v = VariantOf(self);
    BeginSwap(v);
    g_origResetAfterRender(self);
    EndSwap(v);
}

void Rebuild(void* vehicle, Variant* target) {
    if (!api.EntityDeleteRwObject || !api.AutomobileSetModelIndex || !IsAutomobile(vehicle)) return;
    int model = EntityModel(vehicle);
    BeginSwap(target);
    api.EntityDeleteRwObject(vehicle);
    api.AutomobileSetModelIndex(vehicle, static_cast<unsigned>(model));
    EndSwap(target);
}

float CameraDistance(void* entity) {
    Vec3 cam, p;
    if (!api.camera || !EntityPos(api.camera, cam) || !EntityPos(entity, p)) return 0.0f;
    float dx = p.x - cam.x, dy = p.y - cam.y, dz = p.z - cam.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void UpdateFar() {
    if (!g_lowRender) {
        g_far.clear();
        return;
    }
    int mapped = 0;
    for (auto& [id, name] : g_vehicleVariant)
        if (entities::Vehicle(id)) ++mapped;
    if (mapped <= g_farCount) {
        g_far.clear();
        return;
    }
    for (auto& [id, name] : g_vehicleVariant) {
        void* vehicle = entities::Vehicle(id);
        if (!vehicle) continue;
        float d = CameraDistance(vehicle);
        if (d > g_farDistance + 10.0f) g_far.insert(id);
        else if (d < g_farDistance) g_far.erase(id);
    }
}

void SyncVehicles() {
    if (!g_rebuild) return;
    UpdateFar();
    for (auto& [id, name] : g_vehicleVariant) {
        void* vehicle = entities::Vehicle(id);
        if (!vehicle) continue;
        auto it = g_byName.find(name);
        Variant* want = it != g_byName.end() && it->second->built && it->second->base == EntityModel(vehicle) ? it->second : nullptr;
        if (g_far.count(id)) want = nullptr;
        Variant* have = VariantOf(vehicle);
        if (want == have) continue;
        Rebuild(vehicle, want);
        Log("vehicle %d now %s", id, want ? want->name.c_str() : "original");
    }
}

void* WeaponInfoOf(int model) {
    return model >= 0 && model < kMaxModels ? ModelInfo(model) : nullptr;
}

bool BuildWeapon(WeaponVariant& w) {
    if (!api.SetCurrentTxd) return false;
    uint8_t* mi = static_cast<uint8_t*>(WeaponInfoOf(w.model));
    if (!mi || !LoadDict(w.name, w.txd, w.dict)) return false;
    models::LoadOriginal(w.model);

    size_t size = std::max(layout.weaponInfoSize, WeaponModelInfoSize());
    std::vector<uint8_t> backup(mi, mi + size);
    RpClump* clump = ReadClumpWithTextures(dl::PathOf(w.dff), w.dict, false);

    if (!clump) {
        std::memcpy(mi, backup.data(), size);
        Log("weapon variant %s dff load failed: %s", w.name.c_str(), w.dff.c_str());
        return false;
    }

    api.WeaponSetClump(mi, clump);
    w.rw = Field<void*>(mi, kMiRwObject);
    std::memcpy(mi, backup.data(), size);
    w.built = true;
    Log("weapon variant %s built on model %d from %s/%s", w.name.c_str(), w.model, w.dff.c_str(), w.txd.c_str());
    return true;
}

WeaponVariant* WeaponVariantOf(void* ped, int model) {
    if (!ped || g_playerWeapon.empty()) return nullptr;
    int playerId = entities::PlayerOfPed(ped);
    if (playerId < 0) return nullptr;
    auto pit = g_playerWeapon.find(playerId);
    if (pit == g_playerWeapon.end()) return nullptr;
    auto it = pit->second.find(model);
    if (it == pit->second.end()) return nullptr;
    auto wit = g_weaponByName.find(it->second);
    if (wit == g_weaponByName.end() || !wit->second->built || wit->second->model != model) return nullptr;
    return wit->second;
}

void HookAddWeaponModel(void* self, int model) {
    if (self) g_pedWeapon[self] = model;
    WeaponVariant* w = WeaponVariantOf(self, model);
    uint8_t* mi = w ? static_cast<uint8_t*>(WeaponInfoOf(model)) : nullptr;
    if (!mi || !Field<void*>(mi, kMiRwObject)) {
        g_origAddWeapon(self, model);
        return;
    }
    std::swap(Field<void*>(mi, kMiRwObject), w->rw);
    g_origAddWeapon(self, model);
    std::swap(Field<void*>(mi, kMiRwObject), w->rw);
}

void HookRemoveWeaponModel(void* self, int model) {
    auto it = g_pedWeapon.find(self);
    if (it != g_pedWeapon.end() && (model == -1 || it->second == model)) g_pedWeapon.erase(it);
    g_origRemoveWeapon(self, model);
}

void RefreshPlayerWeapon(int playerId, int model) {
    void* ped = entities::Ped(playerId);
    if (!ped || !g_origAddWeapon || !g_origRemoveWeapon) return;
    auto it = g_pedWeapon.find(ped);
    if (it == g_pedWeapon.end() || it->second != model) return;
    HookRemoveWeaponModel(ped, model);
    HookAddWeaponModel(ped, model);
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
    if (name.empty() || !WeaponInfoOf(model) || g_weaponByName.count(name)) return;
    if (!IsSafeName(Arg(a, 2)) || !IsSafeName(Arg(a, 3))) return;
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
}

void Register(const Args& a) {
    const std::string& name = Arg(a, 0);
    int base = ToInt(Arg(a, 1), -1);
    if (name.empty() || base < 400 || base > 611 || !ModelInfo(base)) return;
    if (!IsSafeName(Arg(a, 2)) || !IsSafeName(Arg(a, 3))) return;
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
    if (Arg(a, 1).empty()) {
        auto it = g_vehicleVariant.find(vehicleId);
        if (it == g_vehicleVariant.end()) return;
        g_vehicleVariant.erase(it);
        if (void* vehicle = entities::Vehicle(vehicleId))
            if (VariantOf(vehicle)) Rebuild(vehicle, nullptr);
        return;
    }
    g_vehicleVariant[vehicleId] = Arg(a, 1);
}

template <typename T>
void HookSym(T target, void* fn, T* original, const char* name) {
    if (!target) return;
    bool ok = aml::Hook(reinterpret_cast<uintptr_t>(target), fn, reinterpret_cast<void**>(original));
    if (!ok) Log("hook %s failed", name);
}

}

void Init() {
    g_rebuild = aml::CfgInt("variants", "rebuild_spawned", 1) != 0;
    g_lowRender = aml::CfgInt("variants", "low_render", 1) != 0;
    g_farDistance = static_cast<float>(aml::CfgInt("variants", "far_distance", 60));
    g_farCount = aml::CfgInt("variants", "far_count", 15);
    HookSym(api.VehicleSetupRender, reinterpret_cast<void*>(&HookSetupRender), &g_origSetupRender, "SetupRender");
    HookSym(api.VehicleResetAfterRender, reinterpret_cast<void*>(&HookResetAfterRender), &g_origResetAfterRender, "ResetAfterRender");
    HookSym(api.PedAddWeaponModel, reinterpret_cast<void*>(&HookAddWeaponModel), &g_origAddWeapon, "AddWeaponModel");
    HookSym(api.PedRemoveWeaponModel, reinterpret_cast<void*>(&HookRemoveWeaponModel), &g_origRemoveWeapon, "RemoveWeaponModel");
    Log("variant hooks: render %s, weapon %s", g_origSetupRender && g_origResetAfterRender ? "ok" : "missing", g_origAddWeapon ? "ok" : "missing");
    net::On("vvar", Register);
    net::On("vset", Assign);
    net::On("wvar", RegisterWeapon);
    net::On("wset", AssignWeapon);
    net::OnReset([] {
        g_vehicleVariant.clear();
        g_playerWeapon.clear();
    });
}

void Process() {
    uint32_t now = Ticks();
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
    if (g_origSetupRender && g_origResetAfterRender) SyncVehicles();
}

ScopedSwap::ScopedSwap(Variant* v) : variant_(v) {
    BeginSwap(variant_);
}

ScopedSwap::~ScopedSwap() {
    EndSwap(variant_);
}

Variant* ActiveVariant(void* vehicle) {
    return VariantOf(vehicle);
}

const std::string& VariantName(const Variant* v) {
    static const std::string empty;
    return v ? v->name : empty;
}

bool VariantAutoRHD(const Variant* v) {
    return v && v->autoRhd;
}

bool IsAutomobile(void* vehicle) {
    return vehicle && api.automobileVtable && *static_cast<uintptr_t*>(vehicle) == api.automobileVtable;
}

}
