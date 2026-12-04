#include "effects.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "util.h"

#include "plugin.h"
#include "common.h"
#include "CCamera.h"
#include "CEntity.h"
#include "CPostEffects.h"
#include "FxManager_c.h"
#include "FxSystem_c.h"

#include <windows.h>

#include <unordered_map>

namespace sx::effects {

namespace {

struct ActiveFx {
    FxSystem_c* system = nullptr;
    DWORD expires = 0;
    std::string type;
    int target = -1;
    CEntity* entity = nullptr;
};

struct PostFxState {
    bool* flag;
    bool forced = false;
    bool value = false;
};

std::unordered_map<int, ActiveFx> g_fx;
std::unordered_map<std::string, PostFxState> g_postfx;

void KillFx(int handle) {
    auto it = g_fx.find(handle);
    if (it == g_fx.end()) return;
    if (it->second.system) it->second.system->Kill();
    g_fx.erase(it);
}

CEntity* ResolveEntity(const std::string& type, int id) {
    if (type == "p") return samp::PlayerPed(id);
    if (type == "v") return samp::Vehicle(id);
    if (type == "o") return samp::Object(id);
    return nullptr;
}

void SpawnFx(const Args& a) {
    int handle = ToInt(Arg(a, 0), -1);
    std::string name = Arg(a, 1);
    if (!IsSafeName(name)) return;
    std::string type = Arg(a, 2);
    int target = ToInt(Arg(a, 3), -1);
    CEntity* ent = ResolveEntity(type, target);
    RwV3d pos{ToFloat(Arg(a, 4)), ToFloat(Arg(a, 5)), ToFloat(Arg(a, 6))};
    int duration = ToInt(Arg(a, 7), 0);

    RwMatrix* parent = nullptr;
    bool attached = !type.empty() && type != "w";
    if (attached) {
        if (!ent || !ent->m_pRwObject || handle < 0) return;
        parent = RwFrameGetMatrix(reinterpret_cast<RwFrame*>(ent->m_pRwObject->parent));
    }

    FxSystem_c* fx = g_fxMan.CreateFxSystem(const_cast<char*>(name.c_str()), &pos, parent, true);
    if (!fx) {
        Log("fx '%s' not found", name.c_str());
        return;
    }
    if (!attached && (duration == 0 || handle < 0)) {
        fx->PlayAndKill();
        return;
    }
    KillFx(handle);
    fx->Play();
    if (attached && duration == 0) duration = 5000;
    g_fx[handle] = {fx, duration > 0 ? GetTickCount() + static_cast<DWORD>(duration) : 0, attached ? type : std::string(), target, ent};
}

void SetPostFx(const Args& a) {
    auto it = g_postfx.find(Arg(a, 0));
    if (it == g_postfx.end()) return;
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
    float force = ToFloat(Arg(a, 0), 0.05f);
    const CVector& p = TheCamera.m_mCameraMatrix.pos;
    TheCamera.CamShake(force, p.x, p.y, p.z);
}

void Reset() {
    for (auto& [h, fx] : g_fx)
        if (fx.system) fx.system->Kill();
    g_fx.clear();
    for (auto& [name, state] : g_postfx) {
        if (state.forced) *state.flag = false;
        state.forced = false;
    }
}

}

void Init() {
    g_postfx = {
        {"nightvision", {&CPostEffects::m_bNightVision}},
        {"heathaze", {&CPostEffects::m_bHeatHazeFX}},
        {"grain", {&CPostEffects::m_bGrainEnable}},
        {"cctv", {&CPostEffects::m_bCCTV}},
        {"speedfx", {&CPostEffects::m_bSpeedFX}},
        {"darkness", {&CPostEffects::m_bDarknessFilter}},
        {"radiosity", {&CPostEffects::m_bRadiosity}},
        {"rain", {&CPostEffects::m_bRainEnable}},
    };
    net::On("fx", SpawnFx);
    net::On("fxstop", [](const Args& a) { KillFx(ToInt(Arg(a, 0), -1)); });
    net::On("postfx", SetPostFx);
    net::On("shake", Shake);
    net::OnReset(Reset);
}

void Process() {
    DWORD now = GetTickCount();
    for (auto it = g_fx.begin(); it != g_fx.end();) {
        bool expired = it->second.expires && static_cast<int>(now - it->second.expires) >= 0;
        bool orphaned = !it->second.type.empty() && ResolveEntity(it->second.type, it->second.target) != it->second.entity;
        if (expired || orphaned) {
            if (it->second.system) it->second.system->Kill();
            it = g_fx.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& [name, state] : g_postfx)
        if (state.forced) *state.flag = state.value;
}

}
