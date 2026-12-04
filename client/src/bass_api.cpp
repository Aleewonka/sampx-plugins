#include "bass_api.h"
#include "util.h"

namespace sx::bass {

namespace {

using ErrorGetCodeFn = int(WINAPI*)();
using InitFn = BOOL(WINAPI*)(int, DWORD, DWORD, HWND, const void*);
using GetDeviceFn = DWORD(WINAPI*)();
using SampleLoadFn = HSAMPLE(WINAPI*)(BOOL, const void*, QWORD, DWORD, DWORD, DWORD);
using HandleFn = BOOL(WINAPI*)(DWORD);
using SampleGetChannelFn = DWORD(WINAPI*)(HSAMPLE, DWORD);
using StreamCreateFileFn = HSTREAM(WINAPI*)(BOOL, const void*, QWORD, QWORD, DWORD);
using ChannelIsActiveFn = DWORD(WINAPI*)(DWORD);
using ChannelGetInfoFn = BOOL(WINAPI*)(DWORD, BASS_CHANNELINFO*);
using ChannelPlayFn = BOOL(WINAPI*)(DWORD, BOOL);
using ChannelSetAttributeFn = BOOL(WINAPI*)(DWORD, DWORD, float);

struct Api {
    ErrorGetCodeFn errorGetCode = nullptr;
    InitFn init = nullptr;
    GetDeviceFn getDevice = nullptr;
    SampleLoadFn sampleLoad = nullptr;
    HandleFn sampleFree = nullptr;
    SampleGetChannelFn sampleGetChannel = nullptr;
    StreamCreateFileFn streamCreateFile = nullptr;
    HandleFn streamFree = nullptr;
    ChannelIsActiveFn channelIsActive = nullptr;
    ChannelGetInfoFn channelGetInfo = nullptr;
    HandleFn channelFree = nullptr;
    HandleFn channelStop = nullptr;
    ChannelPlayFn channelPlay = nullptr;
    ChannelSetAttributeFn channelSetAttribute = nullptr;
};

Api g_api;
bool g_loaded = false;
bool g_tried = false;

template <typename T>
bool Resolve(HMODULE mod, T& out, const char* name) {
    out = reinterpret_cast<T>(GetProcAddress(mod, name));
    return out != nullptr;
}

}

bool Load() {
    if (g_tried) return g_loaded;
    g_tried = true;
    HMODULE mod = GetModuleHandleA("bass.dll");
    if (!mod) mod = LoadLibraryA("bass.dll");
    if (!mod) {
        Log("bass.dll not found, sound disabled");
        return false;
    }
    bool ok = Resolve(mod, g_api.errorGetCode, "BASS_ErrorGetCode")
        && Resolve(mod, g_api.init, "BASS_Init")
        && Resolve(mod, g_api.getDevice, "BASS_GetDevice")
        && Resolve(mod, g_api.sampleLoad, "BASS_SampleLoad")
        && Resolve(mod, g_api.sampleFree, "BASS_SampleFree")
        && Resolve(mod, g_api.sampleGetChannel, "BASS_SampleGetChannel")
        && Resolve(mod, g_api.streamCreateFile, "BASS_StreamCreateFile")
        && Resolve(mod, g_api.streamFree, "BASS_StreamFree")
        && Resolve(mod, g_api.channelIsActive, "BASS_ChannelIsActive")
        && Resolve(mod, g_api.channelGetInfo, "BASS_ChannelGetInfo")
        && Resolve(mod, g_api.channelStop, "BASS_ChannelStop")
        && Resolve(mod, g_api.channelPlay, "BASS_ChannelPlay")
        && Resolve(mod, g_api.channelSetAttribute, "BASS_ChannelSetAttribute");
    Resolve(mod, g_api.channelFree, "BASS_ChannelFree");
    if (!ok) {
        Log("bass.dll is missing required exports, sound disabled");
        return false;
    }
    Log(g_api.channelFree ? "bass loaded" : "bass loaded (legacy, no BASS_ChannelFree)");
    g_loaded = true;
    return true;
}

bool Available() { return g_loaded; }

int ErrorGetCode() { return g_loaded ? g_api.errorGetCode() : BASS_ERROR_INIT; }

BOOL Init(int device, DWORD freq, DWORD flags, HWND win, const void* dsguid) {
    return g_loaded && g_api.init(device, freq, flags, win, dsguid);
}

DWORD GetDevice() { return g_loaded ? g_api.getDevice() : static_cast<DWORD>(-1); }

HSAMPLE SampleLoad(BOOL mem, const void* file, QWORD offset, DWORD length, DWORD max, DWORD flags) {
    return g_loaded ? g_api.sampleLoad(mem, file, offset, length, max, flags) : 0;
}

BOOL SampleFree(HSAMPLE handle) { return g_loaded && g_api.sampleFree(handle); }

DWORD SampleGetChannel(HSAMPLE handle, DWORD flags) {
    return g_loaded ? g_api.sampleGetChannel(handle, flags) : 0;
}

HSTREAM StreamCreateFile(BOOL mem, const void* file, QWORD offset, QWORD length, DWORD flags) {
    return g_loaded ? g_api.streamCreateFile(mem, file, offset, length, flags) : 0;
}

DWORD ChannelIsActive(DWORD handle) { return g_loaded ? g_api.channelIsActive(handle) : BASS_ACTIVE_STOPPED; }

BOOL ChannelGetInfo(DWORD handle, BASS_CHANNELINFO* info) { return g_loaded && g_api.channelGetInfo(handle, info); }

BOOL ChannelFree(DWORD handle) {
    if (!g_loaded || !handle) return FALSE;
    if (g_api.channelFree) return g_api.channelFree(handle);
    if (g_api.streamFree(handle)) return TRUE;
    return g_api.channelStop(handle);
}

BOOL ChannelPlay(DWORD handle, BOOL restart) { return g_loaded && g_api.channelPlay(handle, restart); }

BOOL ChannelSetAttribute(DWORD handle, DWORD attrib, float value) {
    return g_loaded && g_api.channelSetAttribute(handle, attrib, value);
}

}
