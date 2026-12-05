#include "effects.h"
#include "entities.h"
#include "gta.h"
#include "protocol.h"
#include "util.h"

#include <string>
#include <unordered_map>

namespace sx::effects {

namespace {

using namespace sx::gta;

struct ActiveFx {
    FxSystem* system = nullptr;
    uint32_t expires = 0;
};

struct PostFxState {
    bool* flag = nullptr;
    bool forced = false;
    bool value = false;
};

std::unordered_map<int, ActiveFx> g_fx;
std::unordered_map<std::string, PostFxState> g_postfx;

void KillFx(int handle) {
    auto it = g_fx.find(handle);
    if (it == g_fx.end()) return;
    if (it->second.system && api.FxKill) api.FxKill(it->second.system);
    g_fx.erase(it);
}

void SpawnFx(const Args& a) {
    if (!api.CreateFxSystem || !api.fxManager) return;
    int handle = ToInt(Arg(a, 0), -1);
    std::string name = Arg(a, 1);
    if (!IsSafeName(name)) return;
    std::string type = Arg(a, 2);
    RwV3d pos{ToFloat(Arg(a, 4)), ToFloat(Arg(a, 5)), ToFloat(Arg(a, 6))};
    if (!type.empty() && type != "w") {
        Vec3 base;
        if (type.size() != 1 || !entities::Position(type[0], ToInt(Arg(a, 3), -1), base)) return;
        pos.x += base.x;
        pos.y += base.y;
        pos.z += base.z;
    }
    int duration = ToInt(Arg(a, 7), 0);

    FxSystem* fx = api.CreateFxSystem(api.fxManager, name.c_str(), &pos, nullptr, 1);
    if (!fx) {
        Log("fx '%s' not found", name.c_str());
        return;
    }
    if (duration == 0 || handle < 0) {
        api.FxPlayAndKill(fx);
        return;
    }
    KillFx(handle);
    api.FxPlay(fx);
    g_fx[handle] = {fx, duration > 0 ? Ticks() + static_cast<uint32_t>(duration) : 0};
}

void SetPostFx(const Args& a) {
    auto it = g_postfx.find(Arg(a, 0));
    if (it == g_postfx.end() || !it->second.flag) return;
    int v = ToInt(Arg(a, 1), -1);
    if (v < 0) {
        it->second.forced = false;
        *it->second.flag = false;
        return;
    }
    it->second.forced = true;
    it->second.value = v != 0;
}

void Shake(const Args& a) {
    if (api.CamShakeNoPos && api.camera) api.CamShakeNoPos(api.camera, ToFloat(Arg(a, 0), 0.05f));
}

void Reset() {
    for (auto& [h, fx] : g_fx)
        if (fx.system && api.FxKill) api.FxKill(fx.system);
    g_fx.clear();
    for (auto& [name, state] : g_postfx) {
        if (state.forced && state.flag) *state.flag = false;
        state.forced = false;
    }
}

bool* PostFxFlag(const char* name) {
    auto* p = reinterpret_cast<bool*>(Sym(Member("CPostEffects", name, "E")));
    if (!p) Log("postfx: missing CPostEffects::%s", name);
    return p;
}

}

void Init() {
    g_postfx = {
        {"nightvision", {PostFxFlag("m_bNightVision")}},
        {"heathaze", {PostFxFlag("m_bHeatHazeFX")}},
        {"grain", {PostFxFlag("m_bGrainEnable")}},
        {"cctv", {PostFxFlag("m_bCCTV")}},
        {"speedfx", {PostFxFlag("m_bSpeedFX")}},
        {"darkness", {PostFxFlag("m_bDarknessFilter")}},
        {"radiosity", {PostFxFlag("m_bRadiosity")}},
        {"rain", {PostFxFlag("m_bRainEnable")}},
    };
    net::On("fx", SpawnFx);
    net::On("fxstop", [](const Args& a) { KillFx(ToInt(Arg(a, 0), -1)); });
    net::On("postfx", SetPostFx);
    net::On("shake", Shake);
    net::OnReset(Reset);
}

void Process() {
    uint32_t now = Ticks();
    for (auto it = g_fx.begin(); it != g_fx.end();) {
        if (it->second.expires && static_cast<int32_t>(now - it->second.expires) >= 0) {
            if (it->second.system && api.FxKill) api.FxKill(it->second.system);
            it = g_fx.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& [name, state] : g_postfx)
        if (state.forced && state.flag) *state.flag = state.value;
}

}
