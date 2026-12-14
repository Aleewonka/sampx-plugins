#include "vehicle_seats.h"
#include "models.h"
#include "protocol.h"
#include "util.h"
#include "variants.h"

#include "plugin.h"
#include "CModelInfo.h"
#include "CPed.h"
#include "CTaskComplexEnterCar.h"
#include "CVehicle.h"
#include "CVehicleModelInfo.h"
#include "eTaskType.h"

#include "safetyhook.hpp"

#include <cctype>
#include <cmath>
#include <string>
#include <unordered_map>

namespace sx::vehicle_seats {

namespace {

constexpr uintptr_t kSetPedPositionInCar = 0x5DF910;
constexpr uintptr_t kGetPositionToOpenCarDoor = 0x64E740;
constexpr uintptr_t kComputeDoorFlag = 0x64E550;
constexpr uintptr_t kIsRoomForPedToLeaveCar = 0x6504C0;
constexpr uintptr_t kComputeTargetDoorToExit = 0x64F110;
constexpr uintptr_t kComputeTargetDoorToEnterAsPassenger = 0x64F190;
constexpr uintptr_t kComputePassengerIndexFromCarDoor = 0x64F1E0;
constexpr uintptr_t kComputeSlowJackedPed = 0x64F070;
constexpr uintptr_t kGetNearestCarPassengerDoor = 0x650BB0;
constexpr uintptr_t kGetNearestCarDoor = 0x6528F0;
constexpr uintptr_t kEnterCarOppositeDoorFlag = 0x63AB70;
constexpr uintptr_t kEnterCarCreateSubTask = 0x63E040;

constexpr int kDoorFrontRight = 8;
constexpr int kDoorFrontLeft = 10;
constexpr int kDriveAuto = 0;
constexpr int kDriveLHD = 1;
constexpr int kDriveRHD = 2;

std::unordered_map<int, int> g_modelOverride;
std::unordered_map<std::string, int> g_variantOverride;
int g_mirrorFrontDoorQuery = 0;

SafetyHookInline g_setPedPosHook;
SafetyHookInline g_getDoorPosHook;
SafetyHookInline g_computeDoorFlagHook;
SafetyHookInline g_isRoomToLeaveHook;
SafetyHookInline g_targetDoorExitHook;
SafetyHookInline g_targetDoorPassHook;
SafetyHookInline g_passIndexDoorHook;
SafetyHookInline g_slowJackedPedHook;
SafetyHookInline g_nearestPassDoorHook;
SafetyHookInline g_nearestDoorHook;
SafetyHookInline g_oppositeDoorHook;
SafetyHookInline g_createSubTaskHook;

std::string Lower(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

int SwapFrontDoor(int doorId) {
    if (doorId == kDoorFrontRight) return kDoorFrontLeft;
    if (doorId == kDoorFrontLeft) return kDoorFrontRight;
    return doorId;
}

bool IsEligibleAutomobile(const CVehicle* vehicle) {
    if (!vehicle) return false;
    if (vehicle->m_nVehicleSubClass != VEHICLE_AUTOMOBILE) return false;
    if (vehicle->bIsBus) return false;
    if (vehicle->m_pHandlingData && vehicle->m_pHandlingData->m_bTandemSeats) return false;
    return true;
}

bool IsRightHandDrive(const CVehicle* vehicle, const variants::Variant* variant) {
    if (!IsEligibleAutomobile(vehicle)) return false;
    if (variant) {
        auto it = g_variantOverride.find(Lower(variants::VariantName(variant)));
        if (it != g_variantOverride.end()) return it->second == kDriveRHD;
        if (variants::VariantAutoRHD(variant)) return true;
    }
    auto mit = g_modelOverride.find(vehicle->m_nModelIndex);
    if (mit != g_modelOverride.end()) return mit->second == kDriveRHD;
    return models::IsModelAutoRHD(vehicle->m_nModelIndex);
}

CVehicleModelInfo* VehicleInfo(int model) {
    CBaseModelInfo* mi = model >= 0 ? CModelInfo::GetModelInfo(model) : nullptr;
    return mi && mi->GetModelType() == MODEL_INFO_VEHICLE ? static_cast<CVehicleModelInfo*>(mi) : nullptr;
}

struct MirrorQueryScope {
    bool active = false;
    explicit MirrorQueryScope(bool enable) : active(enable) {
        if (active) ++g_mirrorFrontDoorQuery;
    }
    ~MirrorQueryScope() {
        if (active) --g_mirrorFrontDoorQuery;
    }
};

void __fastcall HookSetPedPositionInCar(CPed* self, void*) {
    CVehicle* vehicle = self ? self->m_pVehicle : nullptr;
    variants::Variant* variant = variants::ActiveVariant(vehicle);
    variants::ScopedSwap swap(variant);

    if (IsRightHandDrive(vehicle, variant)) {
        if (CVehicleModelInfo* mi = VehicleInfo(vehicle->m_nModelIndex); mi && mi->m_pVehicleStruct) {
            CVector& seat = mi->m_pVehicleStruct->m_avDummyPos[4];
            const float savedX = seat.x;
            // GTA SA negates front-seat X for drivers; temporarily invert so driver lands on +X.
            seat.x = -std::abs(savedX);
            g_setPedPosHook.thiscall<void>(self);
            seat.x = savedX;
            return;
        }
    }
    g_setPedPosHook.thiscall<void>(self);
}

CVector* __cdecl HookGetPositionToOpenCarDoor(CVector* out, const CVehicle* vehicle, int doorId) {
    auto* mutVeh = const_cast<CVehicle*>(vehicle);
    variants::Variant* variant = variants::ActiveVariant(mutVeh);
    variants::ScopedSwap swap(variant);

    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variant)) {
        doorId = SwapFrontDoor(doorId);
    }
    if (vehicle) {
        if (CVehicleModelInfo* mi = VehicleInfo(vehicle->m_nModelIndex); mi && mi->m_pVehicleStruct) {
            CVector& seat = mi->m_pVehicleStruct->m_avDummyPos[4];
            if (seat.x < 0.0f) {
                const float savedX = seat.x;
                seat.x = std::abs(savedX);
                CVector* res = g_getDoorPosHook.ccall<CVector*>(out, vehicle, doorId);
                seat.x = savedX;
                return res;
            }
        }
    }
    return g_getDoorPosHook.ccall<CVector*>(out, vehicle, doorId);
}

int __cdecl HookComputeDoorFlag(const CVehicle* vehicle, int doorId, bool checkVehicleType) {
    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<CVehicle*>(vehicle)))) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_computeDoorFlagHook.ccall<int>(vehicle, doorId, checkVehicleType);
}

bool __cdecl HookIsRoomForPedToLeaveCar(const CVehicle* vehicle, int doorId, CVector* pos) {
    auto* mutVeh = const_cast<CVehicle*>(vehicle);
    variants::Variant* variant = variants::ActiveVariant(mutVeh);
    variants::ScopedSwap swap(variant);
    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variant)) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_isRoomToLeaveHook.ccall<bool>(vehicle, doorId, pos);
}

int __cdecl HookComputeTargetDoorToExit(const CVehicle* vehicle, const CPed* ped) {
    int door = g_targetDoorExitHook.ccall<int>(vehicle, ped);
    if (IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<CVehicle*>(vehicle)))) {
        return SwapFrontDoor(door);
    }
    return door;
}

int __cdecl HookComputeTargetDoorToEnterAsPassenger(const CVehicle* vehicle, int passengerIdx) {
    int door = g_targetDoorPassHook.ccall<int>(vehicle, passengerIdx);
    if (door == kDoorFrontRight && IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<CVehicle*>(vehicle)))) {
        return kDoorFrontLeft;
    }
    return door;
}

int __cdecl HookComputePassengerIndexFromCarDoor(const CVehicle* vehicle, int doorId) {
    if (IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<CVehicle*>(vehicle)))) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_passIndexDoorHook.ccall<int>(vehicle, doorId);
}

CPed* __cdecl HookComputeSlowJackedPed(const CVehicle* vehicle, int doorId) {
    if (IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<CVehicle*>(vehicle)))) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_slowJackedPedHook.ccall<CPed*>(vehicle, doorId);
}

bool __cdecl HookGetNearestCarPassengerDoor(const CPed* ped, const CVehicle* vehicle, CVector* outPos, int* outDoorId,
                                            bool checkOccupied, bool checkEnterable, bool checkRoom) {
    variants::Variant* variant = variants::ActiveVariant(const_cast<CVehicle*>(vehicle));
    variants::ScopedSwap swap(variant);
    const bool rhd = IsRightHandDrive(vehicle, variant);
    MirrorQueryScope mirror(rhd);

    bool ok = g_nearestPassDoorHook.ccall<bool>(ped, vehicle, outPos, outDoorId, checkOccupied, checkEnterable, checkRoom);
    if (rhd && outDoorId) *outDoorId = SwapFrontDoor(*outDoorId);
    return ok;
}

bool __cdecl HookGetNearestCarDoor(const CPed* ped, const CVehicle* vehicle, CVector* outPos, int* doorId) {
    variants::Variant* variant = variants::ActiveVariant(const_cast<CVehicle*>(vehicle));
    variants::ScopedSwap swap(variant);
    const bool rhd = IsRightHandDrive(vehicle, variant);
    if (rhd && doorId) *doorId = SwapFrontDoor(*doorId);
    MirrorQueryScope mirror(rhd);

    bool ok = g_nearestDoorHook.ccall<bool>(ped, vehicle, outPos, doorId);
    if (rhd && doorId) *doorId = SwapFrontDoor(*doorId);
    return ok;
}

int __fastcall HookComputeTargetDoorOppositeToFlag(CTaskComplexEnterCar* self, void*) {
    if (self && self->m_bAsDriver && IsRightHandDrive(self->m_pTargetVehicle, variants::ActiveVariant(self->m_pTargetVehicle))) {
        return self->m_nTargetDoor == kDoorFrontLeft ? kDoorFrontRight : 0;
    }
    return g_oppositeDoorHook.thiscall<int>(self);
}

CTask* __fastcall HookCreateSubTask(CTaskComplexEnterCar* self, void*, int taskType, CPed* ped) {
    if (self && self->m_bAsDriver && taskType == TASK_SIMPLE_CAR_SHUFFLE &&
        self->m_nTargetDoor == kDoorFrontRight &&
        IsRightHandDrive(self->m_pTargetVehicle, variants::ActiveVariant(self->m_pTargetVehicle))) {
        taskType = TASK_SIMPLE_CAR_SET_PED_IN_AS_DRIVER;
    }
    return g_createSubTaskHook.thiscall<CTask*>(self, taskType, ped);
}

void OnDriveSide(const Args& a) {
    const std::string& kind = Arg(a, 0);
    const std::string& target = Arg(a, 1);
    int side = ToInt(Arg(a, 2), kDriveAuto);
    if (side < kDriveAuto || side > kDriveRHD) return;

    if (kind == "m") {
        int model = ToInt(target, -1);
        if (model < 400 || model > 611) return;
        if (side == kDriveAuto) g_modelOverride.erase(model);
        else g_modelOverride[model] = side;
    } else if (kind == "v") {
        if (target.empty()) return;
        std::string key = Lower(target);
        if (side == kDriveAuto) g_variantOverride.erase(key);
        else g_variantOverride[key] = side;
    }
}

void Reset() {
    g_modelOverride.clear();
    g_variantOverride.clear();
    g_mirrorFrontDoorQuery = 0;
}

}

void Init() {
    net::On("vdrive", OnDriveSide);
    net::OnReset(Reset);

    g_setPedPosHook = safetyhook::create_inline(reinterpret_cast<void*>(kSetPedPositionInCar), reinterpret_cast<void*>(&HookSetPedPositionInCar));
    g_getDoorPosHook = safetyhook::create_inline(reinterpret_cast<void*>(kGetPositionToOpenCarDoor), reinterpret_cast<void*>(&HookGetPositionToOpenCarDoor));
    g_computeDoorFlagHook = safetyhook::create_inline(reinterpret_cast<void*>(kComputeDoorFlag), reinterpret_cast<void*>(&HookComputeDoorFlag));
    g_isRoomToLeaveHook = safetyhook::create_inline(reinterpret_cast<void*>(kIsRoomForPedToLeaveCar), reinterpret_cast<void*>(&HookIsRoomForPedToLeaveCar));
    g_targetDoorExitHook = safetyhook::create_inline(reinterpret_cast<void*>(kComputeTargetDoorToExit), reinterpret_cast<void*>(&HookComputeTargetDoorToExit));
    g_targetDoorPassHook = safetyhook::create_inline(reinterpret_cast<void*>(kComputeTargetDoorToEnterAsPassenger), reinterpret_cast<void*>(&HookComputeTargetDoorToEnterAsPassenger));
    g_passIndexDoorHook = safetyhook::create_inline(reinterpret_cast<void*>(kComputePassengerIndexFromCarDoor), reinterpret_cast<void*>(&HookComputePassengerIndexFromCarDoor));
    g_slowJackedPedHook = safetyhook::create_inline(reinterpret_cast<void*>(kComputeSlowJackedPed), reinterpret_cast<void*>(&HookComputeSlowJackedPed));
    g_nearestPassDoorHook = safetyhook::create_inline(reinterpret_cast<void*>(kGetNearestCarPassengerDoor), reinterpret_cast<void*>(&HookGetNearestCarPassengerDoor));
    g_nearestDoorHook = safetyhook::create_inline(reinterpret_cast<void*>(kGetNearestCarDoor), reinterpret_cast<void*>(&HookGetNearestCarDoor));
    g_oppositeDoorHook = safetyhook::create_inline(reinterpret_cast<void*>(kEnterCarOppositeDoorFlag), reinterpret_cast<void*>(&HookComputeTargetDoorOppositeToFlag));
    g_createSubTaskHook = safetyhook::create_inline(reinterpret_cast<void*>(kEnterCarCreateSubTask), reinterpret_cast<void*>(&HookCreateSubTask));

    bool ok = g_setPedPosHook && g_getDoorPosHook && g_computeDoorFlagHook && g_isRoomToLeaveHook &&
              g_targetDoorExitHook && g_targetDoorPassHook && g_passIndexDoorHook && g_slowJackedPedHook &&
              g_nearestPassDoorHook && g_nearestDoorHook && g_oppositeDoorHook && g_createSubTaskHook;
    Log("vehicle seat hooks %s", ok ? "installed" : "partial/failed");
}

}
