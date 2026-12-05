#include "entities.h"
#include "protocol.h"
#include "util.h"

#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace sx::entities {

namespace {

using namespace sx::gta;

constexpr float kVehicleMatch = 40.0f;
constexpr float kPedMatch = 10.0f;
constexpr float kKeepMapped = 150.0f;
constexpr uint32_t kHintLife = 8000;

struct Pool {
    uint8_t* objects;
    uint8_t* byteMap;
    int size;
};

struct Hint {
    int model = 0;
    int extra = 0;
    Vec3 pos;
    uint32_t seen = 0;
    void* entity = nullptr;
    int handle = -1;
};

int g_localId = -1;
std::unordered_map<int, Hint> g_vehicles;
std::unordered_map<int, Hint> g_peds;
std::unordered_map<int, Hint> g_objects;
bool g_dirty = false;

Pool* GetPool(void** var) {
    return var ? static_cast<Pool*>(*var) : nullptr;
}

float Dist2(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

template <typename Fn>
void ForEach(void** var, void* (*get)(int), Fn fn) {
    Pool* pool = GetPool(var);
    if (!pool || !get || !pool->byteMap) return;
    for (int i = 0; i < pool->size; ++i) {
        uint8_t flag = pool->byteMap[i];
        if (flag & 0x80) continue;
        int handle = (i << 8) | flag;
        void* e = get(handle);
        if (e) fn(e, handle);
    }
}

bool StillValid(Hint& h, void* (*get)(int)) {
    if (!h.entity || h.handle < 0 || !get) return false;
    if (get(h.handle) != h.entity) {
        h.entity = nullptr;
        h.handle = -1;
        return false;
    }
    return true;
}

void* LocalPed() {
    return api.FindPlayerPed ? api.FindPlayerPed(-1) : nullptr;
}

void ResolveVehicles() {
    std::unordered_set<void*> claimed;
    for (auto& [id, h] : g_vehicles)
        if (StillValid(h, api.GetVehicle) && EntityModel(h.entity) == h.model) claimed.insert(h.entity);
        else h.entity = nullptr;
    for (auto& kv : g_vehicles) {
        Hint& h = kv.second;
        if (h.entity) {
            Vec3 p;
            if (EntityPos(h.entity, p) && Dist2(p, h.pos) <= kKeepMapped * kKeepMapped) continue;
            claimed.erase(h.entity);
            h.entity = nullptr;
        }
        float best = kVehicleMatch * kVehicleMatch;
        ForEach(api.vehiclePool, api.GetVehicle, [&](void* e, int handle) {
            if (claimed.count(e) || EntityModel(e) != h.model) return;
            Vec3 p;
            if (!EntityPos(e, p)) return;
            float d = Dist2(p, h.pos);
            if (d < best) {
                best = d;
                h.entity = e;
                h.handle = handle;
            }
        });
        if (h.entity) claimed.insert(h.entity);
    }
}

void ResolvePeds() {
    void* local = LocalPed();
    std::unordered_set<void*> claimed;
    if (local) claimed.insert(local);
    for (auto& [id, h] : g_peds) {
        if (id == g_localId) {
            h.entity = local;
            h.handle = -1;
            continue;
        }
        if (StillValid(h, api.GetPed)) claimed.insert(h.entity);
    }
    for (auto& kv : g_peds) {
        Hint& h = kv.second;
        if (kv.first == g_localId) continue;
        if (h.entity) {
            Vec3 p;
            if (EntityPos(h.entity, p) && Dist2(p, h.pos) <= kKeepMapped * kKeepMapped) continue;
            claimed.erase(h.entity);
            h.entity = nullptr;
        }
        float best = kPedMatch * kPedMatch;
        ForEach(api.pedPool, api.GetPed, [&](void* e, int handle) {
            if (claimed.count(e)) return;
            Vec3 p;
            if (!EntityPos(e, p)) return;
            float d = Dist2(p, h.pos);
            if (d < best) {
                best = d;
                h.entity = e;
                h.handle = handle;
            }
        });
        if (h.entity) claimed.insert(h.entity);
    }
}

void Expire(std::unordered_map<int, Hint>& m, uint32_t now) {
    for (auto it = m.begin(); it != m.end();) {
        if (now - it->second.seen > kHintLife) it = m.erase(it);
        else ++it;
    }
}

void OnHints(const Args& a) {
    uint32_t now = Ticks();
    for (const auto& item : a) {
        Args f = Split(item, ',');
        if (f.size() < 6) continue;
        int id = ToInt(f[1], -1);
        if (id < 0) continue;
        std::unordered_map<int, Hint>* target = nullptr;
        if (f[0] == "v") target = &g_vehicles;
        else if (f[0] == "p") target = &g_peds;
        else if (f[0] == "o") target = &g_objects;
        if (!target) continue;
        Hint& h = (*target)[id];
        int model = ToInt(f[2]);
        if (target == &g_vehicles && h.model != model) h.entity = nullptr;
        h.model = model;
        h.extra = f.size() > 6 ? ToInt(f[6]) : 1;
        h.pos = {ToFloat(f[3]), ToFloat(f[4]), ToFloat(f[5])};
        h.seen = now;
    }
    g_dirty = true;
}

void Reset() {
    g_localId = -1;
    g_vehicles.clear();
    g_peds.clear();
    g_objects.clear();
}

void* Lookup(std::unordered_map<int, Hint>& m, int id, void* (*get)(int)) {
    auto it = m.find(id);
    if (it == m.end()) return nullptr;
    if (id == g_localId && &m == &g_peds) return LocalPed();
    return StillValid(it->second, get) ? it->second.entity : nullptr;
}

}

void Init() {
    net::On("me", [](const Args& a) { g_localId = ToInt(Arg(a, 0), -1); });
    net::On("ent", OnHints);
    net::OnReset(Reset);
}

void Process() {
    if (!g_dirty) return;
    g_dirty = false;
    uint32_t now = Ticks();
    Expire(g_vehicles, now);
    Expire(g_peds, now);
    Expire(g_objects, now);
    ResolveVehicles();
    ResolvePeds();
}

int LocalId() {
    return g_localId;
}

void* Vehicle(int id) {
    return Lookup(g_vehicles, id, api.GetVehicle);
}

void* Ped(int id) {
    if (id == g_localId) return LocalPed();
    return Lookup(g_peds, id, api.GetPed);
}

int PlayerOfPed(void* ped) {
    if (!ped) return -1;
    if (g_localId >= 0 && ped == LocalPed()) return g_localId;
    for (auto& [id, h] : g_peds)
        if (h.entity == ped) return id;
    return -1;
}

int VehicleOf(void* vehicle) {
    if (!vehicle) return -1;
    for (auto& [id, h] : g_vehicles)
        if (h.entity == vehicle) return id;
    return -1;
}

bool EngineOn(void* vehicle) {
    for (auto& [id, h] : g_vehicles)
        if (h.entity == vehicle) return h.extra != 0;
    return false;
}

bool Position(char type, int id, Vec3& out) {
    if (type == 'p') return EntityPos(Ped(id), out);
    if (type == 'v') return EntityPos(Vehicle(id), out);
    if (type == 'o') {
        auto it = g_objects.find(id);
        if (it == g_objects.end()) return false;
        out = it->second.pos;
        return true;
    }
    return false;
}

void ForEachVehicle(void (*fn)(void*, int, void*), void* user) {
    ForEach(api.vehiclePool, api.GetVehicle, [&](void* e, int handle) { fn(e, handle, user); });
}

}
