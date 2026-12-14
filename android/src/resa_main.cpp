#include "downloader.h"
#include "effects.h"
#include "entities.h"
#include "gta.h"
#include "models.h"
#include "protocol.h"
#include "resa.h"
#include "samp_bridge.h"
#include "sound.h"
#include "timecyc.h"
#include "util.h"
#include "variants.h"
#include "vehicle_seats.h"

#include <cstring>
#include <vector>

#define SX_EXPORT extern "C" __attribute__((visibility("default")))

namespace {

bool g_ready = false;
bool g_started = false;

void Start() {
    g_started = true;
    sx::Log("game running, starting modules");
    sx::models::Init();
    sx::timecyc::Init();
    sx::effects::Init();
    sx::entities::Init();
    sx::sound::Init();
    sx::variants::Init();
    sx::vehicle_seats::Init();
    sx::dl::Init();
    sx::samp::Init(&sx::net::FilterChat);
}

}

static std::vector<uint64_t> g_resolved;

static void Resolve(void* (*get)(int), int count, const int* ids, const int* handles, const uint64_t* ptrs, void (*apply)(int, const int*, const uint64_t*)) {
    if (count <= 0 || !ids) {
        apply(0, nullptr, nullptr);
        return;
    }
    g_resolved.assign(count, 0);
    for (int i = 0; i < count; ++i) {
        void* p = get && handles ? get(handles[i]) : nullptr;
        g_resolved[i] = p ? reinterpret_cast<uintptr_t>(p) : (ptrs ? ptrs[i] : 0);
    }
    apply(count, ids, g_resolved.data());
}

SX_EXPORT int sampx_resa_init(const char* dataDir, const char* configPath) {
    if (g_ready) return 1;
    sx::resa::SetPaths(dataDir, configPath);
    sx::Log("sampx resamp loaded (data %s)", dataDir ? dataDir : "?");
    if (!sx::gta::Init()) {
        sx::Log("libGTASA.so not found, sampx disabled");
        return 0;
    }
    g_ready = true;
    return 1;
}

SX_EXPORT int sampx_resa_version(void) {
    return sx::net::kProtocolVersion;
}

SX_EXPORT void sampx_resa_state(int connected, int localId) {
    if (!g_ready) return;
    sx::resa::SetConnected(connected != 0);
    if (connected) sx::entities::SetLocalId(localId);
}

SX_EXPORT void sampx_resa_vehicles(int count, const int* ids, const int* handles, const uint64_t* ptrs) {
    if (g_started) Resolve(sx::gta::api.GetVehicle, count, ids, handles, ptrs, &sx::entities::SetExternalVehicles);
}

SX_EXPORT void sampx_resa_peds(int count, const int* ids, const int* handles, const uint64_t* ptrs) {
    if (g_started) Resolve(sx::gta::api.GetPed, count, ids, handles, ptrs, &sx::entities::SetExternalPeds);
}

SX_EXPORT int sampx_resa_chat(const char* text) {
    if (!g_ready || !text) return 0;
    return sx::resa::OnChat(text) ? 1 : 0;
}

SX_EXPORT int sampx_resa_outgoing(char* buf, int size) {
    if (!g_ready || !buf || size <= 1) return 0;
    std::string cmd;
    if (!sx::resa::PopOutgoing(cmd)) return 0;
    if (cmd.size() >= static_cast<size_t>(size)) cmd.resize(size - 1);
    std::memcpy(buf, cmd.data(), cmd.size());
    buf[cmd.size()] = 0;
    return static_cast<int>(cmd.size());
}

SX_EXPORT void sampx_resa_tick(void) {
    if (!g_ready) return;
    if (!g_started) Start();
    sx::gta::CheckEntityLayout();
    sx::net::Process();
    sx::dl::Process();
    sx::models::Process();
    sx::effects::Process();
    sx::entities::Process();
    sx::sound::Process();
    sx::variants::Process();
}
