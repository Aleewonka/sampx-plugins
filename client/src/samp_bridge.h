#pragma once
#include <cstdint>

class CPed;
class CVehicle;
class CObject;

namespace sx::samp {

enum class Version { None, Unknown, R1, DL };

using ChatFilter = bool (*)(uint32_t color, const char* text);
using VehicleCreateBefore = void (*)(int vehicleId, int model);
using VehicleCreateAfter = void (*)(int vehicleId);

Version Detect();
const char* VersionName();
bool Init(ChatFilter filter);
void SetVehicleCreateCallbacks(VehicleCreateBefore before, VehicleCreateAfter after);
bool IsConnected();
void SendCommand(const char* text);
int LocalPlayerId();
CPed* PlayerPed(int playerId);
CVehicle* Vehicle(int vehicleId);
CObject* Object(int objectId);
void SetCursor(bool show);

namespace r1 {
bool IsConnected();
void SendCommand(const char* text);
int LocalPlayerId();
CPed* PlayerPed(int playerId);
CVehicle* Vehicle(int vehicleId);
CObject* Object(int objectId);
bool ChatReady();
void SetCursor(bool show);
}

namespace dl {
bool IsConnected();
void SendCommand(const char* text);
int LocalPlayerId();
CPed* PlayerPed(int playerId);
CVehicle* Vehicle(int vehicleId);
CObject* Object(int objectId);
bool ChatReady();
void SetCursor(bool show);
}

}
