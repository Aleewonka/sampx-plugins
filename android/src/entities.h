#pragma once
#include "gta.h"

namespace sx::entities {

void Init();
void Process();
int LocalId();
void* Vehicle(int id);
void* Ped(int id);
int PlayerOfPed(void* ped);
int VehicleOf(void* vehicle);
bool EngineOn(void* vehicle);
bool Position(char type, int id, gta::Vec3& out);
void ForEachVehicle(void (*fn)(void* vehicle, int handle, void* user), void* user);

void SetExternalVehicles(int count, const int* ids, const uint64_t* ptrs);
void SetExternalPeds(int count, const int* ids, const uint64_t* ptrs);
void SetLocalId(int id);

}
