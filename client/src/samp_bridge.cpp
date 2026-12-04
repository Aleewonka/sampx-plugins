#include "samp_bridge.h"
#include "util.h"

#include <windows.h>

#include "safetyhook.hpp"

namespace sx::samp {

namespace {

constexpr uint32_t kEntryR1 = 0x31DF13;
constexpr uint32_t kEntryDL = 0xFDB60;
constexpr uint32_t kAddMessageR1 = 0x645A0;
constexpr uint32_t kAddMessageDL = 0x67BE0;
constexpr uint32_t kVehicleCreateR1 = 0x1B590;
constexpr uint32_t kVehicleCreateDL = 0x1EB40;

#pragma pack(push, 1)
struct VehicleInfoHead {
    uint16_t id;
    int model;
};
#pragma pack(pop)
static_assert(sizeof(VehicleInfoHead) == 6);

Version g_version = Version::None;
ChatFilter g_filter = nullptr;
SafetyHookInline g_addMessageHook;
bool g_hooked = false;
VehicleCreateBefore g_beforeCreate = nullptr;
VehicleCreateAfter g_afterCreate = nullptr;
SafetyHookInline g_vehicleCreateHook;

void __fastcall HookAddMessage(void* self, void*, uint32_t color, const char* text) {
    if (g_filter && text && g_filter(color, text)) return;
    g_addMessageHook.thiscall<void>(self, color, text);
}

int __fastcall HookVehicleCreate(void* self, void*, VehicleInfoHead* info) {
    if (g_beforeCreate && info) g_beforeCreate(info->id, info->model);
    int result = g_vehicleCreateHook.thiscall<int>(self, info);
    if (g_afterCreate && info) g_afterCreate(info->id);
    return result;
}

uintptr_t Base() {
    return reinterpret_cast<uintptr_t>(GetModuleHandleA("samp.dll"));
}

}

Version Detect() {
    if (g_version == Version::R1 || g_version == Version::DL || g_version == Version::Unknown) return g_version;
    uintptr_t base = Base();
    if (!base) return Version::None;
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    switch (nt->OptionalHeader.AddressOfEntryPoint) {
    case kEntryR1: g_version = Version::R1; break;
    case kEntryDL: g_version = Version::DL; break;
    default: g_version = Version::Unknown; break;
    }
    Log("samp.dll entry 0x%X -> %s", nt->OptionalHeader.AddressOfEntryPoint, VersionName());
    return g_version;
}

const char* VersionName() {
    switch (g_version) {
    case Version::R1: return "037R1";
    case Version::DL: return "03DL";
    case Version::Unknown: return "unknown";
    default: return "none";
    }
}

bool Init(ChatFilter filter) {
    if (g_hooked) return true;
    Version v = Detect();
    if (v != Version::R1 && v != Version::DL) return false;
    bool ready = v == Version::R1 ? r1::ChatReady() : dl::ChatReady();
    if (!ready) return false;
    g_filter = filter;
    uintptr_t target = Base() + (v == Version::R1 ? kAddMessageR1 : kAddMessageDL);
    g_addMessageHook = safetyhook::create_inline(reinterpret_cast<void*>(target), reinterpret_cast<void*>(&HookAddMessage));
    g_hooked = static_cast<bool>(g_addMessageHook);
    Log("chat hook %s", g_hooked ? "installed" : "failed");
    uintptr_t createTarget = Base() + (v == Version::R1 ? kVehicleCreateR1 : kVehicleCreateDL);
    g_vehicleCreateHook = safetyhook::create_inline(reinterpret_cast<void*>(createTarget), reinterpret_cast<void*>(&HookVehicleCreate));
    Log("vehicle create hook %s", g_vehicleCreateHook ? "installed" : "failed");
    return g_hooked;
}

void SetVehicleCreateCallbacks(VehicleCreateBefore before, VehicleCreateAfter after) {
    g_beforeCreate = before;
    g_afterCreate = after;
}

bool IsConnected() {
    switch (g_version) {
    case Version::R1: return r1::IsConnected();
    case Version::DL: return dl::IsConnected();
    default: return false;
    }
}

void SendCommand(const char* text) {
    switch (g_version) {
    case Version::R1: r1::SendCommand(text); break;
    case Version::DL: dl::SendCommand(text); break;
    default: break;
    }
}

int LocalPlayerId() {
    switch (g_version) {
    case Version::R1: return r1::LocalPlayerId();
    case Version::DL: return dl::LocalPlayerId();
    default: return -1;
    }
}

CPed* PlayerPed(int playerId) {
    switch (g_version) {
    case Version::R1: return r1::PlayerPed(playerId);
    case Version::DL: return dl::PlayerPed(playerId);
    default: return nullptr;
    }
}

CVehicle* Vehicle(int vehicleId) {
    switch (g_version) {
    case Version::R1: return r1::Vehicle(vehicleId);
    case Version::DL: return dl::Vehicle(vehicleId);
    default: return nullptr;
    }
}

CObject* Object(int objectId) {
    switch (g_version) {
    case Version::R1: return r1::Object(objectId);
    case Version::DL: return dl::Object(objectId);
    default: return nullptr;
    }
}

void SetCursor(bool show) {
    switch (g_version) {
    case Version::R1: r1::SetCursor(show); break;
    case Version::DL: dl::SetCursor(show); break;
    default: break;
    }
}

}
