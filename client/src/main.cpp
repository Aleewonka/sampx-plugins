#include "plugin.h"

#include "anim.h"
#include "downloader.h"
#include "effects.h"
#include "models.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "sound.h"
#include "timecyc.h"
#include "ui.h"
#include "variants.h"
#include "vehicle_seats.h"
#include "window.h"
#include "util.h"

#include "safetyhook.hpp"

using namespace plugin;

namespace {

constexpr uintptr_t kGameProcess = 0x53BEE0;
constexpr uintptr_t kRender2dStuff = 0x53E230;

SafetyHookInline g_processHook;
SafetyHookInline g_renderHook;
bool g_started = false;
bool g_sampReady = false;

void Tick() {
    if (!g_started) {
        g_started = true;
        sx::Log("game process running");
        sx::anim::Init();
        sx::models::Init();
        sx::timecyc::Init();
        sx::sound::Init();
        sx::effects::Init();
        sx::ui::Init();
        sx::dl::Init();
        sx::variants::Init();
        sx::vehicle_seats::Init();
        sx::samp::SetVehicleCreateCallbacks(&sx::variants::BeforeVehicleCreate, &sx::variants::AfterVehicleCreate);
        sx::sound::InstallHooks();
    }
    if (!g_sampReady) {
        g_sampReady = sx::samp::Init(&sx::net::FilterChat);
        if (!g_sampReady) return;
    }
    sx::net::Process();
    sx::dl::Process();
    sx::models::Process();
    sx::variants::Process();
    sx::effects::Process();
    sx::sound::Process();
    sx::ui::Process();
}

void __cdecl HookedProcess() {
    g_processHook.call();
    Tick();
}

void __cdecl HookedRender2dStuff() {
    g_renderHook.call();
    if (g_sampReady) sx::ui::Render();
}

class SampX {
public:
    SampX() {
        sx::Log("sampx loaded (game version %u)", GetGameVersion());
        sx::window::Init();

        g_processHook = safetyhook::create_inline(reinterpret_cast<void*>(kGameProcess), reinterpret_cast<void*>(&HookedProcess));
        g_renderHook = safetyhook::create_inline(reinterpret_cast<void*>(kRender2dStuff), reinterpret_cast<void*>(&HookedRender2dStuff));
        sx::Log("process hook %s, render hook %s", g_processHook ? "installed" : "failed", g_renderHook ? "installed" : "failed");

        Events::d3dResetEvent += [] {
            if (g_started) sx::ui::OnDeviceReset();
        };

        Events::shutdownRwEvent += [] {
            if (!g_started) return;
            sx::ui::Shutdown();
            sx::sound::Shutdown();
            sx::dl::Shutdown();
        };
    }
} g_sampx;

}
