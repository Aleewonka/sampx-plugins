#include "aml.h"
#include "downloader.h"
#include "effects.h"
#include "entities.h"
#include "gta.h"
#include "models.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "sound.h"
#include "timecyc.h"
#include "util.h"
#include "variants.h"
#include "vehicle_seats.h"

namespace {

void (*g_origProcess)() = nullptr;
bool g_started = false;
bool g_sampReady = false;

void Tick() {
    if (!g_started) {
        g_started = true;
        sx::Log("game process running");
        sx::models::Init();
        sx::timecyc::Init();
        sx::effects::Init();
        sx::entities::Init();
        sx::sound::Init();
        sx::variants::Init();
        sx::vehicle_seats::Init();
        sx::dl::Init();
    }
    sx::gta::CheckEntityLayout();
    if (!g_sampReady) {
        g_sampReady = sx::samp::Init(&sx::net::FilterChat);
        if (!g_sampReady) return;
    }
    sx::net::Process();
    sx::dl::Process();
    sx::models::Process();
    sx::effects::Process();
    sx::entities::Process();
    sx::sound::Process();
    sx::variants::Process();
}

void HookedProcess() {
    g_origProcess();
    Tick();
}

}

extern "C" void OnModLoad() {
    sx::Log("sampx android loaded (build " __DATE__ " " __TIME__ ")");
    if (!sx::gta::Init()) {
        sx::Log("libGTASA.so not found, sampx disabled");
        return;
    }
    bool ok = sx::aml::Hook(reinterpret_cast<uintptr_t>(sx::gta::api.GameProcess), reinterpret_cast<void*>(&HookedProcess), reinterpret_cast<void**>(&g_origProcess));
    sx::Log("process hook %s", ok ? "installed" : "failed");
}
