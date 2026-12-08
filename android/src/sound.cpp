#include "sound.h"
#include "aml.h"
#include "downloader.h"
#include "entities.h"
#include "gta.h"
#include "protocol.h"
#include "util.h"

#if defined(SAMPX_RESAMP)
using AudioSoundHandle = void*;
using AudioVoiceHandle = void*;
struct IAudio {
    AudioSoundHandle LoadFromFile(const char*) { return nullptr; }
    AudioVoiceHandle Play(AudioSoundHandle, float, bool) { return nullptr; }
    void SetVolume(AudioVoiceHandle, float) {}
    bool IsPlaying(AudioVoiceHandle) { return false; }
    void Stop(AudioVoiceHandle) {}
};
#define AUDIO_INTERFACE_STR "none"
static void* GetInterface(const char*) { return nullptr; }
#else
#include <mod/iaudio.h>
#include <mod/interface.h>
#endif

#include <dlfcn.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sx::sound {

namespace {

using namespace sx::gta;

constexpr int kFirstVehicle = 400;
constexpr int kVehicleCount = 212;
constexpr uint8_t kSoundTypeBicycle = 2;
constexpr uint32_t kBassLoop = 4;
constexpr uint32_t kBassOverPos = 0x20000;
constexpr uint32_t kAttribFreq = 1;
constexpr uint32_t kAttribVol = 2;
constexpr uint32_t kAttribPan = 3;
constexpr uint32_t kErrorInit = 8;
constexpr uint32_t kErrorAlready = 14;

struct Bass {
    int (*Init)(int, uint32_t, uint32_t, void*, void*) = nullptr;
    uint32_t (*GetDevice)() = nullptr;
    int (*ErrorGetCode)() = nullptr;
    uint32_t (*StreamCreateFile)(int, const void*, uint64_t, uint64_t, uint32_t) = nullptr;
    int (*StreamFree)(uint32_t) = nullptr;
    uint32_t (*SampleLoad)(int, const void*, uint64_t, uint32_t, uint32_t, uint32_t) = nullptr;
    uint32_t (*SampleGetChannel)(uint32_t, int) = nullptr;
    int (*SampleFree)(uint32_t) = nullptr;
    int (*ChannelPlay)(uint32_t, int) = nullptr;
    int (*ChannelStop)(uint32_t) = nullptr;
    int (*ChannelSetAttribute)(uint32_t, uint32_t, float) = nullptr;
    int (*ChannelGetAttribute)(uint32_t, uint32_t, float*) = nullptr;
    uint32_t (*ChannelIsActive)(uint32_t) = nullptr;
};

struct Voice {
    uint32_t bass = 0;
    AudioVoiceHandle aml = nullptr;
    float baseFreq = 44100.0f;
    uint32_t started = 0;
    explicit operator bool() const { return bass || aml; }
};

enum class Attach { World, Player, Vehicle, Object };

struct Emitter {
    Voice voice;
    Attach attach = Attach::World;
    int target = -1;
    Vec3 offset;
    float range = 0.0f;
    float volume = 1.0f;
    bool loop = false;
};

struct WeaponSound {
    std::string file;
    uint32_t sample = 0;
    float range = 60.0f;
    float volume = 1.0f;
};

struct EngineSound {
    std::string file;
    float range = 50.0f;
    float volume = 1.0f;
    float minPitch = 0.6f;
    float maxPitch = 1.8f;
    bool mute = true;
};

struct EngineVoice {
    Voice voice;
    Vec3 last;
    uint32_t lastTick = 0;
    float speed = 0.0f;
    bool seen = false;
};

Bass g_bass;
bool g_bassTried = false;
bool g_bassReady = false;
IAudio* g_aml = nullptr;
bool g_amlTried = false;
float g_master = 1.0f;
void (*g_origWeaponFire)(void*, int, void*, int) = nullptr;

std::unordered_map<std::string, AudioSoundHandle> g_amlSounds;
std::unordered_map<int, Emitter> g_emitters;
std::vector<Voice> g_oneShots;
std::unordered_map<int, WeaponSound> g_weaponSounds;
std::unordered_map<int, int> g_weaponSwaps;
std::unordered_map<int, EngineSound> g_engineSounds;
std::unordered_map<void*, EngineVoice> g_engineVoices;
std::unordered_map<int, std::vector<uint8_t>> g_audioBackup;

template <typename T>
bool BassSym(void* lib, T& out, const char* name) {
    out = reinterpret_cast<T>(lib ? dlsym(lib, name) : nullptr);
    if (!out) out = reinterpret_cast<T>(aml::Sym("libbass.so", name));
    return out != nullptr;
}

bool LoadBass() {
    if (g_bassTried) return g_bassReady;
    g_bassTried = true;
    void* lib = dlopen("libbass.so", RTLD_NOW | RTLD_NOLOAD);
    if (!lib) lib = dlopen("libbass.so", RTLD_NOW);
    bool ok = BassSym(lib, g_bass.Init, "BASS_Init") && BassSym(lib, g_bass.GetDevice, "BASS_GetDevice") &&
              BassSym(lib, g_bass.ErrorGetCode, "BASS_ErrorGetCode") && BassSym(lib, g_bass.StreamCreateFile, "BASS_StreamCreateFile") &&
              BassSym(lib, g_bass.StreamFree, "BASS_StreamFree") && BassSym(lib, g_bass.SampleLoad, "BASS_SampleLoad") &&
              BassSym(lib, g_bass.SampleGetChannel, "BASS_SampleGetChannel") && BassSym(lib, g_bass.SampleFree, "BASS_SampleFree") &&
              BassSym(lib, g_bass.ChannelPlay, "BASS_ChannelPlay") && BassSym(lib, g_bass.ChannelStop, "BASS_ChannelStop") &&
              BassSym(lib, g_bass.ChannelSetAttribute, "BASS_ChannelSetAttribute") &&
              BassSym(lib, g_bass.ChannelGetAttribute, "BASS_ChannelGetAttribute") &&
              BassSym(lib, g_bass.ChannelIsActive, "BASS_ChannelIsActive");
    if (!ok) {
        Log("libbass.so not available, using AML audio (no pitch/pan)");
        return false;
    }
    if (g_bass.GetDevice() == 0xFFFFFFFFu && g_bass.ErrorGetCode() == static_cast<int>(kErrorInit)) {
        if (!g_bass.Init(-1, 44100, 0, nullptr, nullptr) && g_bass.ErrorGetCode() != static_cast<int>(kErrorAlready)) {
            Log("BASS_Init failed (%d), using AML audio", g_bass.ErrorGetCode());
            return false;
        }
    }
    g_bassReady = true;
    Log("audio backend: bass");
    return true;
}

IAudio* Aml() {
    if (!g_amlTried) {
        g_amlTried = true;
        g_aml = static_cast<IAudio*>(GetInterface(AUDIO_INTERFACE_STR));
        Log("AML audio interface %s", g_aml ? "found" : "missing");
    }
    return g_aml;
}

bool Ready() {
    return LoadBass() || Aml();
}

AudioSoundHandle AmlSound(const std::string& path) {
    auto it = g_amlSounds.find(path);
    if (it != g_amlSounds.end()) return it->second;
    AudioSoundHandle s = Aml() ? g_aml->LoadFromFile(path.c_str()) : nullptr;
    g_amlSounds[path] = s;
    return s;
}

void Apply(Voice& v, float volume, float pan, float pitch) {
    volume = std::clamp(volume * g_master, 0.0f, 1.0f);
    if (v.bass) {
        g_bass.ChannelSetAttribute(v.bass, kAttribVol, volume);
        g_bass.ChannelSetAttribute(v.bass, kAttribPan, std::clamp(pan, -1.0f, 1.0f));
        if (pitch > 0.0f) g_bass.ChannelSetAttribute(v.bass, kAttribFreq, v.baseFreq * pitch);
    } else if (v.aml) {
        g_aml->SetVolume(v.aml, volume);
    }
}

Voice Start(const std::string& path, bool loop, float volume, float pan) {
    Voice v;
    if (LoadBass()) {
        v.bass = g_bass.StreamCreateFile(0, path.c_str(), 0, 0, loop ? kBassLoop : 0);
        if (v.bass) {
            float f = 0.0f;
            if (g_bass.ChannelGetAttribute(v.bass, kAttribFreq, &f) && f > 0.0f) v.baseFreq = f;
            Apply(v, volume, pan, 0.0f);
            g_bass.ChannelPlay(v.bass, 0);
        }
        return v;
    }
    if (AudioSoundHandle s = AmlSound(path)) {
        v.aml = g_aml->Play(s, std::clamp(volume * g_master, 0.0f, 1.0f), loop);
        v.started = Ticks();
    }
    return v;
}

bool Alive(const Voice& v) {
    if (v.bass) return g_bass.ChannelIsActive(v.bass) != 0;
    if (v.aml) return g_aml->IsPlaying(v.aml) || Ticks() - v.started < 1500;
    return false;
}

void Stop(Voice& v) {
    if (v.bass) g_bass.StreamFree(v.bass);
    else if (v.aml) g_aml->Stop(v.aml);
    v = {};
}

bool CameraPos(Vec3& out) {
    return api.camera && EntityPos(api.camera, out);
}

void Spatial(const Vec3& pos, float range, float& att, float& pan) {
    Vec3 cam, right;
    att = 1.0f;
    pan = 0.0f;
    if (!CameraPos(cam)) return;
    float dx = pos.x - cam.x, dy = pos.y - cam.y, dz = pos.z - cam.z;
    float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (range > 0.0f) {
        float a = std::clamp(1.0f - dist / range, 0.0f, 1.0f);
        att = a * a;
    }
    if (dist > 0.01f && CameraRight(right)) pan = std::clamp((dx * right.x + dy * right.y + dz * right.z) / dist, -1.0f, 1.0f) * 0.85f;
}

bool ResolveEmitter(const Emitter& e, Vec3& out) {
    if (e.attach == Attach::World) {
        out = e.offset;
        return true;
    }
    char type = e.attach == Attach::Player ? 'p' : e.attach == Attach::Vehicle ? 'v' : 'o';
    Vec3 base;
    if (!entities::Position(type, e.target, base)) return false;
    out = {base.x + e.offset.x, base.y + e.offset.y, base.z + e.offset.z};
    return true;
}

void UpdateEmitter(Emitter& e) {
    if (e.range <= 0.0f) {
        Apply(e.voice, e.volume, 0.0f, 0.0f);
        return;
    }
    Vec3 p;
    if (!ResolveEmitter(e, p)) {
        Apply(e.voice, 0.0f, 0.0f, 0.0f);
        return;
    }
    float att, pan;
    Spatial(p, e.range, att, pan);
    Apply(e.voice, e.volume * att, pan, 0.0f);
}

void StopEmitter(int handle) {
    auto it = g_emitters.find(handle);
    if (it == g_emitters.end()) return;
    Stop(it->second.voice);
    g_emitters.erase(it);
}

Attach ParseAttach(const std::string& s) {
    if (s == "p") return Attach::Player;
    if (s == "v") return Attach::Vehicle;
    if (s == "o") return Attach::Object;
    return Attach::World;
}

void PlaySfx(const Args& a) {
    int handle = ToInt(Arg(a, 0), -1);
    std::string file = Arg(a, 1);
    if (!IsSafeName(file)) return;
    Emitter e;
    e.attach = ParseAttach(Arg(a, 2));
    e.target = ToInt(Arg(a, 3), -1);
    e.offset = {ToFloat(Arg(a, 4)), ToFloat(Arg(a, 5)), ToFloat(Arg(a, 6))};
    e.range = ToFloat(Arg(a, 7), 0.0f);
    e.volume = std::clamp(ToFloat(Arg(a, 8), 1.0f), 0.0f, 2.0f);
    e.loop = ToInt(Arg(a, 9), 0) != 0;
    dl::WhenReady({file}, [handle, file, e]() mutable {
        if (!Ready()) return;
        StopEmitter(handle);
        e.voice = Start(dl::PathOf(file), e.loop, 0.0f, 0.0f);
        if (!e.voice) return;
        UpdateEmitter(e);
        if (handle >= 0) g_emitters[handle] = e;
        else g_oneShots.push_back(e.voice);
    });
}

void SetWeaponSound(const Args& a) {
    int weapon = ToInt(Arg(a, 0), -1);
    if (weapon < 0 || weapon > 60) return;
    std::string file = Arg(a, 1);
    if (auto it = g_weaponSounds.find(weapon); it != g_weaponSounds.end()) {
        if (it->second.sample && g_bassReady) g_bass.SampleFree(it->second.sample);
        g_weaponSounds.erase(it);
    }
    if (file.empty() || !IsSafeName(file)) return;
    float range = ToFloat(Arg(a, 2), 60.0f);
    float volume = ToFloat(Arg(a, 3), 1.0f);
    dl::WhenReady({file}, [weapon, file, range, volume] {
        if (!Ready()) return;
        WeaponSound s{file, 0, range, volume};
        if (g_bassReady) s.sample = g_bass.SampleLoad(0, dl::PathOf(file).c_str(), 0, 0, 24, kBassOverPos);
        else AmlSound(dl::PathOf(file));
        g_weaponSounds[weapon] = s;
    });
}

void HookWeaponFire(void* self, int type, void* entity, int eventId) {
    auto it = g_weaponSounds.find(type);
    if (it != g_weaponSounds.end() && entity) {
        Vec3 p;
        float att = 1.0f, pan = 0.0f;
        if (EntityPos(entity, p)) Spatial(p, it->second.range, att, pan);
        Voice v;
        if (g_bassReady && it->second.sample) {
            v.bass = g_bass.SampleGetChannel(it->second.sample, 0);
            if (v.bass) {
                Apply(v, it->second.volume * att, pan, 0.0f);
                g_bass.ChannelPlay(v.bass, 1);
            }
        } else if (g_aml) {
            if (AudioSoundHandle s = AmlSound(dl::PathOf(it->second.file))) g_aml->Play(s, std::clamp(it->second.volume * att * g_master, 0.0f, 1.0f), false);
        }
        return;
    }
    if (auto sw = g_weaponSwaps.find(type); sw != g_weaponSwaps.end()) type = sw->second;
    g_origWeaponFire(self, type, entity, eventId);
}

uint8_t* Settings(int model) {
    if (!api.vehicleAudioSettings || model < kFirstVehicle || model >= kFirstVehicle + kVehicleCount) return nullptr;
    return api.vehicleAudioSettings + static_cast<size_t>(model - kFirstVehicle) * layout.audioSettingsSize;
}

void Backup(int model) {
    uint8_t* s = Settings(model);
    if (s && !g_audioBackup.count(model)) g_audioBackup[model].assign(s, s + layout.audioSettingsSize);
}

void WriteSettings(int model, const uint8_t* data) {
    uint8_t* s = Settings(model);
    if (!s || !data) return;
    aml::Unprotect(reinterpret_cast<uintptr_t>(s), layout.audioSettingsSize);
    std::memcpy(s, data, layout.audioSettingsSize);
}

void SwapVehicleSound(const Args& a) {
    int model = ToInt(Arg(a, 0), -1);
    int as = ToInt(Arg(a, 1), -1);
    if (!Settings(model)) return;
    Backup(model);
    if (!Settings(as)) {
        WriteSettings(model, g_audioBackup[model].data());
        return;
    }
    Backup(as);
    WriteSettings(model, g_audioBackup[as].data());
}

void StopEngineVoices(int model) {
    for (auto it = g_engineVoices.begin(); it != g_engineVoices.end();) {
        if (model < 0 || EntityModel(it->first) == model) {
            Stop(it->second.voice);
            it = g_engineVoices.erase(it);
        } else {
            ++it;
        }
    }
}

void SetEngineSound(const Args& a) {
    int model = ToInt(Arg(a, 0), -1);
    if (model < kFirstVehicle || model >= kFirstVehicle + kVehicleCount) return;
    std::string file = Arg(a, 1);
    StopEngineVoices(model);
    if (file.empty() || !IsSafeName(file)) {
        g_engineSounds.erase(model);
        if (g_audioBackup.count(model)) WriteSettings(model, g_audioBackup[model].data());
        return;
    }
    EngineSound s;
    s.file = file;
    s.range = ToFloat(Arg(a, 2), 50.0f);
    s.volume = ToFloat(Arg(a, 3), 1.0f);
    s.minPitch = ToFloat(Arg(a, 4), 0.6f);
    s.maxPitch = ToFloat(Arg(a, 5), 1.8f);
    s.mute = ToInt(Arg(a, 6), 1) != 0;
    if (s.mute && Settings(model)) {
        Backup(model);
        std::vector<uint8_t> muted = g_audioBackup[model];
        muted[0] = kSoundTypeBicycle;
        WriteSettings(model, muted.data());
    }
    g_engineSounds[model] = s;
    dl::WhenReady({file}, [] {});
}

struct EngineCtx {
    uint32_t now;
};

void VisitVehicle(void* v, int, void* user) {
    uint32_t now = static_cast<EngineCtx*>(user)->now;
    auto cfg = g_engineSounds.find(EntityModel(v));
    if (cfg == g_engineSounds.end() || !dl::IsReady(cfg->second.file)) return;
    const EngineSound& s = cfg->second;
    Vec3 p;
    if (!EntityPos(v, p)) return;
    auto& ev = g_engineVoices[v];
    ev.seen = true;
    if (ev.lastTick) {
        float dt = static_cast<float>(now - ev.lastTick) / 1000.0f;
        if (dt > 0.0f && dt < 1.0f) {
            float dx = p.x - ev.last.x, dy = p.y - ev.last.y, dz = p.z - ev.last.z;
            float inst = std::sqrt(dx * dx + dy * dy + dz * dz) / dt * 3.6f;
            ev.speed += (inst - ev.speed) * std::clamp(dt * 4.0f, 0.0f, 1.0f);
        }
    }
    ev.last = p;
    ev.lastTick = now;
    if (!entities::EngineOn(v)) {
        if (ev.voice) Stop(ev.voice);
        return;
    }
    float att, pan;
    Spatial(p, s.range, att, pan);
    if (!ev.voice) {
        if (att <= 0.0f) return;
        ev.voice = Start(dl::PathOf(s.file), true, 0.0f, 0.0f);
        if (!ev.voice) return;
    }
    float load = std::clamp(ev.speed / 160.0f, 0.0f, 1.0f);
    float pitch = s.minPitch + (s.maxPitch - s.minPitch) * load;
    Apply(ev.voice, s.volume * att * (0.6f + 0.4f * load), pan, pitch);
}

void ProcessEngines() {
    if (g_engineSounds.empty()) {
        if (!g_engineVoices.empty()) StopEngineVoices(-1);
        return;
    }
    for (auto& [v, ev] : g_engineVoices) ev.seen = false;
    EngineCtx ctx{Ticks()};
    entities::ForEachVehicle(&VisitVehicle, &ctx);
    for (auto it = g_engineVoices.begin(); it != g_engineVoices.end();) {
        if (!it->second.seen) {
            Stop(it->second.voice);
            it = g_engineVoices.erase(it);
        } else {
            ++it;
        }
    }
}

void Reset() {
    for (auto& [h, e] : g_emitters) Stop(e.voice);
    g_emitters.clear();
    for (auto& v : g_oneShots) Stop(v);
    g_oneShots.clear();
    for (auto& [w, s] : g_weaponSounds)
        if (s.sample && g_bassReady) g_bass.SampleFree(s.sample);
    g_weaponSounds.clear();
    g_weaponSwaps.clear();
    StopEngineVoices(-1);
    g_engineSounds.clear();
    for (auto& [model, data] : g_audioBackup) WriteSettings(model, data.data());
    g_audioBackup.clear();
}

}

void Init() {
    g_master = std::clamp(aml::CfgInt("sound", "volume", 100), 0, 200) / 100.0f;
    if (api.WeaponFire) {
        bool ok = aml::Hook(reinterpret_cast<uintptr_t>(api.WeaponFire), reinterpret_cast<void*>(&HookWeaponFire), reinterpret_cast<void**>(&g_origWeaponFire));
        Log("weapon audio hook %s", ok ? "installed" : "failed");
    }
    if (!api.vehicleAudioSettings) Log("gVehicleAudioSettings missing, original engine sound stays on");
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

void Process() {
    if (g_emitters.empty() && g_oneShots.empty() && g_engineSounds.empty() && g_engineVoices.empty()) return;
    if (!Ready()) return;
    for (auto it = g_emitters.begin(); it != g_emitters.end();) {
        if (!Alive(it->second.voice)) {
            Stop(it->second.voice);
            it = g_emitters.erase(it);
            continue;
        }
        UpdateEmitter(it->second);
        ++it;
    }
    g_oneShots.erase(std::remove_if(g_oneShots.begin(), g_oneShots.end(), [](Voice& v) {
        if (Alive(v)) return false;
        Stop(v);
        return true;
    }), g_oneShots.end());
    ProcessEngines();
}

}
