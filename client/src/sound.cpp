#include "sound.h"
#include "downloader.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "util.h"

#include "plugin.h"
#include "common.h"
#include "CAEVehicleAudioEntity.h"
#include "CAEWeaponAudioEntity.h"
#include "CCamera.h"
#include "CMenuManager.h"
#include "CObject.h"
#include "CPed.h"
#include "CPools.h"
#include "CVehicle.h"

#include "bass_api.h"
#include "safetyhook.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace sx::sound {

namespace {

constexpr uintptr_t kWeaponFire = 0x504F80;
constexpr uintptr_t kVehicleAudioSettings = 0x860AF0;
constexpr int kFirstVehicle = 400;
constexpr int kVehicleCount = 212;

enum class Attach { None, Player, Vehicle, Object };

struct Emitter {
    HCHANNEL channel = 0;
    Attach attach = Attach::None;
    int target = -1;
    CVector pos{};
    float range = 0.0f;
    float volume = 1.0f;
    bool positional = false;
};

struct WeaponSound {
    HSAMPLE sample = 0;
    std::string file;
    float range = 60.0f;
    float volume = 1.0f;
};

struct EngineSound {
    std::string file;
    float range = 50.0f;
    float volume = 1.0f;
    float minPitch = 0.6f;
    float maxPitch = 1.8f;
    bool mute = false;
};

struct EngineVoice {
    HCHANNEL channel = 0;
    float baseFreq = 44100.0f;
};

bool g_bassReady = false;
SafetyHookInline g_weaponFireHook;
std::unordered_map<int, Emitter> g_emitters;
std::unordered_map<int, WeaponSound> g_weaponSounds;
std::unordered_map<int, int> g_weaponSwaps;
std::unordered_map<int, EngineSound> g_engineSounds;
std::unordered_map<CVehicle*, EngineVoice> g_engineVoices;
std::unordered_map<int, tVehicleAudioSettings> g_audioBackup;
std::vector<HCHANNEL> g_oneShots;

tVehicleAudioSettings* AudioSettings() {
    return reinterpret_cast<tVehicleAudioSettings*>(kVehicleAudioSettings);
}

void WriteAudioSettings(int model, const tVehicleAudioSettings& value) {
    auto* dst = &AudioSettings()[model - kFirstVehicle];
    DWORD old;
    VirtualProtect(dst, sizeof(value), PAGE_READWRITE, &old);
    *dst = value;
    VirtualProtect(dst, sizeof(value), old, &old);
}

void BackupAudio(int model) {
    if (!g_audioBackup.contains(model)) g_audioBackup[model] = AudioSettings()[model - kFirstVehicle];
}

bool EnsureBass() {
    if (g_bassReady) return true;
    if (!sx::bass::Load()) return false;
    if (sx::bass::GetDevice() == static_cast<DWORD>(-1) && sx::bass::ErrorGetCode() == BASS_ERROR_INIT) {
        if (!sx::bass::Init(-1, 44100, 0, GetActiveWindow(), nullptr) && sx::bass::ErrorGetCode() != BASS_ERROR_ALREADY) return false;
    }
    g_bassReady = true;
    return true;
}

float MasterVolume() {
    return std::clamp(static_cast<float>(FrontEndMenuManager.m_nPrefsSfxVolume) / 64.0f, 0.0f, 1.0f);
}

void Spatialize(HCHANNEL ch, const CVector& pos, float range, float volume) {
    const CMatrix& cam = TheCamera.m_mCameraMatrix;
    CVector d = pos - cam.pos;
    float dist = d.Magnitude();
    float att = range > 0.0f ? std::clamp(1.0f - dist / range, 0.0f, 1.0f) : 1.0f;
    float pan = 0.0f;
    if (dist > 0.01f) {
        pan = std::clamp(d.Normalized().Dot(cam.right), -1.0f, 1.0f);
    }
    sx::bass::ChannelSetAttribute(ch, BASS_ATTRIB_VOL, volume * att * att * MasterVolume());
    sx::bass::ChannelSetAttribute(ch, BASS_ATTRIB_PAN, pan * 0.85f);
}

bool ResolvePosition(const Emitter& e, CVector& out) {
    CEntity* ent = nullptr;
    switch (e.attach) {
    case Attach::None: out = e.pos; return true;
    case Attach::Player: ent = samp::PlayerPed(e.target); break;
    case Attach::Vehicle: ent = samp::Vehicle(e.target); break;
    case Attach::Object: ent = samp::Object(e.target); break;
    }
    if (!ent) return false;
    out = ent->GetPosition() + e.pos;
    return true;
}

void StopEmitter(int handle) {
    auto it = g_emitters.find(handle);
    if (it == g_emitters.end()) return;
    sx::bass::ChannelFree(it->second.channel);
    g_emitters.erase(it);
}

Attach ParseAttach(const std::string& s) {
    if (s == "p") return Attach::Player;
    if (s == "v") return Attach::Vehicle;
    if (s == "o") return Attach::Object;
    return Attach::None;
}

void PlaySfx(const Args& a) {
    int handle = ToInt(Arg(a, 0), -1);
    std::string file = Arg(a, 1);
    Emitter e;
    e.attach = ParseAttach(Arg(a, 2));
    e.target = ToInt(Arg(a, 3), -1);
    e.pos = CVector(ToFloat(Arg(a, 4)), ToFloat(Arg(a, 5)), ToFloat(Arg(a, 6)));
    e.range = ToFloat(Arg(a, 7), 0.0f);
    e.volume = std::clamp(ToFloat(Arg(a, 8), 1.0f), 0.0f, 2.0f);
    bool loop = ToInt(Arg(a, 9), 0) != 0;
    e.positional = e.range > 0.0f;

    dl::WhenReady({file}, [handle, file, e, loop]() mutable {
        if (!EnsureBass()) return;
        StopEmitter(handle);
        DWORD flags = loop ? BASS_SAMPLE_LOOP : 0;
        e.channel = sx::bass::StreamCreateFile(FALSE, dl::PathOf(file).c_str(), 0, 0, flags);
        if (!e.channel) return;
        if (e.positional) {
            CVector p;
            if (ResolvePosition(e, p)) Spatialize(e.channel, p, e.range, e.volume);
        } else {
            sx::bass::ChannelSetAttribute(e.channel, BASS_ATTRIB_VOL, e.volume * MasterVolume());
        }
        sx::bass::ChannelPlay(e.channel, FALSE);
        if (handle >= 0) g_emitters[handle] = e;
        else g_oneShots.push_back(e.channel);
    });
}

void SetWeaponSound(const Args& a) {
    int weapon = ToInt(Arg(a, 0), -1);
    if (weapon < 0 || weapon > 60) return;
    std::string file = Arg(a, 1);
    if (auto it = g_weaponSounds.find(weapon); it != g_weaponSounds.end()) {
        if (it->second.sample) sx::bass::SampleFree(it->second.sample);
        g_weaponSounds.erase(it);
    }
    if (file.empty()) return;
    float range = ToFloat(Arg(a, 2), 60.0f);
    float volume = ToFloat(Arg(a, 3), 1.0f);
    dl::WhenReady({file}, [weapon, file, range, volume] {
        if (!EnsureBass()) return;
        HSAMPLE s = sx::bass::SampleLoad(FALSE, dl::PathOf(file).c_str(), 0, 0, 24, BASS_SAMPLE_OVER_POS);
        if (!s) return;
        g_weaponSounds[weapon] = {s, file, range, volume};
    });
}

void __fastcall HookWeaponFire(CAEWeaponAudioEntity* self, void*, eWeaponType type, CPhysical* entity, int eventId) {
    int t = static_cast<int>(type);
    if (auto it = g_weaponSounds.find(t); it != g_weaponSounds.end() && it->second.sample && entity) {
        HCHANNEL ch = sx::bass::SampleGetChannel(it->second.sample, FALSE);
        if (ch) {
            Spatialize(ch, entity->GetPosition(), it->second.range, it->second.volume);
            sx::bass::ChannelPlay(ch, TRUE);
        }
        return;
    }
    if (auto it = g_weaponSwaps.find(t); it != g_weaponSwaps.end()) type = static_cast<eWeaponType>(it->second);
    g_weaponFireHook.thiscall<void>(self, type, entity, eventId);
}

void SwapVehicleSound(const Args& a) {
    int model = ToInt(Arg(a, 0), -1);
    int as = ToInt(Arg(a, 1), -1);
    if (model < kFirstVehicle || model >= kFirstVehicle + kVehicleCount) return;
    BackupAudio(model);
    if (as < kFirstVehicle || as >= kFirstVehicle + kVehicleCount) {
        WriteAudioSettings(model, g_audioBackup[model]);
        return;
    }
    BackupAudio(as);
    WriteAudioSettings(model, g_audioBackup[as]);
}

void SetEngineSound(const Args& a) {
    int model = ToInt(Arg(a, 0), -1);
    if (model < kFirstVehicle || model >= kFirstVehicle + kVehicleCount) return;
    std::string file = Arg(a, 1);
    for (auto it = g_engineVoices.begin(); it != g_engineVoices.end();) {
        if (it->first->m_nModelIndex == model) {
            sx::bass::ChannelFree(it->second.channel);
            it = g_engineVoices.erase(it);
        } else {
            ++it;
        }
    }
    if (file.empty()) {
        g_engineSounds.erase(model);
        if (g_audioBackup.contains(model)) WriteAudioSettings(model, g_audioBackup[model]);
        return;
    }
    EngineSound s;
    s.file = file;
    s.range = ToFloat(Arg(a, 2), 50.0f);
    s.volume = ToFloat(Arg(a, 3), 1.0f);
    s.minPitch = ToFloat(Arg(a, 4), 0.6f);
    s.maxPitch = ToFloat(Arg(a, 5), 1.8f);
    s.mute = ToInt(Arg(a, 6), 1) != 0;
    if (s.mute) {
        BackupAudio(model);
        tVehicleAudioSettings muted = g_audioBackup[model];
        muted.m_nVehicleSoundType = VEHICLE_SOUND_BICYCLE;
        WriteAudioSettings(model, muted);
    }
    g_engineSounds[model] = s;
    dl::WhenReady({file}, [] {});
}

void ProcessEngines() {
    std::unordered_set<CVehicle*> alive;
    auto* pool = CPools::ms_pVehiclePool;
    for (int i = 0; pool && i < pool->m_nSize; ++i) {
        CVehicle* v = pool->GetAt(i);
        if (!v) continue;
        auto cfg = g_engineSounds.find(v->m_nModelIndex);
        if (cfg == g_engineSounds.end() || !dl::IsReady(cfg->second.file)) continue;
        alive.insert(v);
        auto& voice = g_engineVoices[v];
        if (!voice.channel) {
            voice.channel = sx::bass::StreamCreateFile(FALSE, dl::PathOf(cfg->second.file).c_str(), 0, 0, BASS_SAMPLE_LOOP);
            if (!voice.channel) continue;
            BASS_CHANNELINFO info{};
            sx::bass::ChannelGetInfo(voice.channel, &info);
            voice.baseFreq = static_cast<float>(info.freq ? info.freq : 44100);
            sx::bass::ChannelPlay(voice.channel, FALSE);
        }
        const auto& s = cfg->second;
        if (!v->bEngineOn) {
            sx::bass::ChannelSetAttribute(voice.channel, BASS_ATTRIB_VOL, 0.0f);
            continue;
        }
        float speed = v->m_vecMoveSpeed.Magnitude() * 50.0f * 3.6f;
        float load = std::clamp(std::fabs(v->m_fGasPedal) * 0.35f + speed / 160.0f, 0.0f, 1.0f);
        float pitch = s.minPitch + (s.maxPitch - s.minPitch) * load;
        sx::bass::ChannelSetAttribute(voice.channel, BASS_ATTRIB_FREQ, voice.baseFreq * pitch);
        Spatialize(voice.channel, v->GetPosition(), s.range, s.volume * (0.6f + 0.4f * load));
    }
    for (auto it = g_engineVoices.begin(); it != g_engineVoices.end();) {
        if (!alive.contains(it->first)) {
            sx::bass::ChannelFree(it->second.channel);
            it = g_engineVoices.erase(it);
        } else {
            ++it;
        }
    }
}

void Reset() {
    for (auto& [h, e] : g_emitters) sx::bass::ChannelFree(e.channel);
    g_emitters.clear();
    for (HCHANNEL ch : g_oneShots) sx::bass::ChannelFree(ch);
    g_oneShots.clear();
    for (auto& [w, s] : g_weaponSounds)
        if (s.sample) sx::bass::SampleFree(s.sample);
    g_weaponSounds.clear();
    g_weaponSwaps.clear();
    for (auto& [v, voice] : g_engineVoices) sx::bass::ChannelFree(voice.channel);
    g_engineVoices.clear();
    g_engineSounds.clear();
    for (auto& [model, settings] : g_audioBackup) WriteAudioSettings(model, settings);
    g_audioBackup.clear();
}

}

void Init() {
    net::On("sfx", PlaySfx);
    net::On("sfxstop", [](const Args& a) { StopEmitter(ToInt(Arg(a, 0), -1)); });
    net::On("wsnd", SetWeaponSound);
    net::On("wswap", [](const Args& a) {
        int w = ToInt(Arg(a, 0), -1);
        int as = ToInt(Arg(a, 1), -1);
        if (as < 0) g_weaponSwaps.erase(w);
        else g_weaponSwaps[w] = as;
    });
    net::On("vsnd", SetEngineSound);
    net::On("vswap", SwapVehicleSound);
    net::OnReset(Reset);
}

void InstallHooks() {
    g_weaponFireHook = safetyhook::create_inline(reinterpret_cast<void*>(kWeaponFire), reinterpret_cast<void*>(&HookWeaponFire));
    Log("weapon audio hook %s", g_weaponFireHook ? "installed" : "failed");
}

void Process() {
    if (!g_bassReady && (g_engineSounds.empty() || !EnsureBass())) return;
    for (auto it = g_emitters.begin(); it != g_emitters.end();) {
        Emitter& e = it->second;
        if (sx::bass::ChannelIsActive(e.channel) == BASS_ACTIVE_STOPPED) {
            sx::bass::ChannelFree(e.channel);
            it = g_emitters.erase(it);
            continue;
        }
        if (e.positional) {
            CVector p;
            if (ResolvePosition(e, p)) Spatialize(e.channel, p, e.range, e.volume);
            else sx::bass::ChannelSetAttribute(e.channel, BASS_ATTRIB_VOL, 0.0f);
        }
        ++it;
    }
    std::erase_if(g_oneShots, [](HCHANNEL ch) {
        if (sx::bass::ChannelIsActive(ch) != BASS_ACTIVE_STOPPED) return false;
        sx::bass::ChannelFree(ch);
        return true;
    });
    ProcessEngines();
}

void Shutdown() {
    Reset();
    g_weaponFireHook = {};
}

}
