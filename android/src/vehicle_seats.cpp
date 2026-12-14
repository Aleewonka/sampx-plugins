#include "vehicle_seats.h"
#include "aml.h"
#include "gta.h"
#include "models.h"
#include "protocol.h"
#include "util.h"
#include "variants.h"

#include <cctype>
#include <cmath>
#include <string>
#include <unordered_map>

namespace sx::vehicle_seats {

namespace {

using namespace sx::gta;

constexpr int kDoorFrontRight = 8;
constexpr int kDoorFrontLeft = 10;
constexpr int kTaskSimpleCarShuffle = 808;
constexpr int kTaskSimpleCarSetPedInAsDriver = 812;
constexpr int kDriveAuto = 0;
constexpr int kDriveLHD = 1;
constexpr int kDriveRHD = 2;

std::unordered_map<int, int> g_modelOverride;
std::unordered_map<std::string, int> g_variantOverride;
int g_mirrorFrontDoorQuery = 0;

void (*g_origSetPedPos)(void*) = nullptr;
Vec3 (*g_origGetDoorPos)(const void*, int) = nullptr;
Vec3* (*g_origGetDoorPosOut)(Vec3*, const void*, int) = nullptr;
int (*g_origComputeDoorFlag)(const void*, int, bool) = nullptr;
bool (*g_origIsRoomToLeave)(const void*, int, Vec3*) = nullptr;
int (*g_origTargetDoorExit)(const void*, const void*) = nullptr;
int (*g_origTargetDoorPass)(const void*, int) = nullptr;
int (*g_origPassIndexDoor)(const void*, int) = nullptr;
void* (*g_origSlowJackedPed)(const void*, int) = nullptr;
bool (*g_origNearestPassDoor)(const void*, const void*, Vec3*, int*, bool, bool, bool) = nullptr;
bool (*g_origNearestDoor)(const void*, const void*, Vec3*, int*) = nullptr;
int (*g_origOppositeDoor)(const void*) = nullptr;
void* (*g_origCreateSubTask)(void*, int, void*) = nullptr;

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

bool IsEligibleAutomobile(const void* vehicle) {
    if (!vehicle) return false;
    auto* mutVeh = const_cast<void*>(vehicle);
    if (!variants::IsAutomobile(mutVeh)) return false;
    int model = EntityModel(mutVeh);
    // Exclude standard buses (Bus 431, Coach 437) which share CAutomobile vtable.
    return model != 431 && model != 437;
}

bool IsRightHandDrive(const void* vehicle, const variants::Variant* variant) {
    if (!IsEligibleAutomobile(vehicle)) return false;
    if (variant) {
        auto it = g_variantOverride.find(Lower(variants::VariantName(variant)));
        if (it != g_variantOverride.end()) return it->second == kDriveRHD;
        if (variants::VariantAutoRHD(variant)) return true;
    }
    int model = EntityModel(const_cast<void*>(vehicle));
    auto mit = g_modelOverride.find(model);
    if (mit != g_modelOverride.end()) return mit->second == kDriveRHD;
    return models::IsModelAutoRHD(model);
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

void HookSetPedPositionInCar(void* self) {
    void* vehicle = self ? Field<void*>(self, layout.pedVehicle) : nullptr;
    variants::Variant* variant = variants::ActiveVariant(vehicle);
    variants::ScopedSwap swap(variant);

    if (IsRightHandDrive(vehicle, variant)) {
        if (Vec3* seat = VehicleFrontSeatDummy(ModelInfo(EntityModel(vehicle)))) {
            const float savedX = seat->x;
            seat->x = -std::abs(savedX);
            g_origSetPedPos(self);
            seat->x = savedX;
            return;
        }
    }
    g_origSetPedPos(self);
}

Vec3 HookGetPositionToOpenCarDoor(const void* vehicle, int doorId) {
    auto* mutVeh = const_cast<void*>(vehicle);
    variants::Variant* variant = variants::ActiveVariant(mutVeh);
    variants::ScopedSwap swap(variant);

    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variant)) {
        doorId = SwapFrontDoor(doorId);
    }
    if (Vec3* seat = vehicle ? VehicleFrontSeatDummy(ModelInfo(EntityModel(mutVeh))) : nullptr; seat && seat->x < 0.0f) {
        const float savedX = seat->x;
        seat->x = std::abs(savedX);
        Vec3 out = g_origGetDoorPos(vehicle, doorId);
        seat->x = savedX;
        return out;
    }
    return g_origGetDoorPos(vehicle, doorId);
}

Vec3* HookGetPositionToOpenCarDoorOut(Vec3* out, const void* vehicle, int doorId) {
    auto* mutVeh = const_cast<void*>(vehicle);
    variants::Variant* variant = variants::ActiveVariant(mutVeh);
    variants::ScopedSwap swap(variant);

    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variant)) {
        doorId = SwapFrontDoor(doorId);
    }
    if (Vec3* seat = vehicle ? VehicleFrontSeatDummy(ModelInfo(EntityModel(mutVeh))) : nullptr; seat && seat->x < 0.0f) {
        const float savedX = seat->x;
        seat->x = std::abs(savedX);
        Vec3* res = g_origGetDoorPosOut(out, vehicle, doorId);
        seat->x = savedX;
        return res;
    }
    return g_origGetDoorPosOut(out, vehicle, doorId);
}

int HookComputeDoorFlag(const void* vehicle, int doorId, bool checkVehicleType) {
    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<void*>(vehicle)))) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_origComputeDoorFlag(vehicle, doorId, checkVehicleType);
}

bool HookIsRoomForPedToLeaveCar(const void* vehicle, int doorId, Vec3* pos) {
    auto* mutVeh = const_cast<void*>(vehicle);
    variants::Variant* variant = variants::ActiveVariant(mutVeh);
    variants::ScopedSwap swap(variant);
    if (g_mirrorFrontDoorQuery > 0 && IsRightHandDrive(vehicle, variant)) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_origIsRoomToLeave(vehicle, doorId, pos);
}

int HookComputeTargetDoorToExit(const void* vehicle, const void* ped) {
    int door = g_origTargetDoorExit(vehicle, ped);
    if (IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<void*>(vehicle)))) {
        return SwapFrontDoor(door);
    }
    return door;
}

int HookComputeTargetDoorToEnterAsPassenger(const void* vehicle, int passengerIdx) {
    int door = g_origTargetDoorPass(vehicle, passengerIdx);
    if (door == kDoorFrontRight && IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<void*>(vehicle)))) {
        return kDoorFrontLeft;
    }
    return door;
}

int HookComputePassengerIndexFromCarDoor(const void* vehicle, int doorId) {
    if (IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<void*>(vehicle)))) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_origPassIndexDoor(vehicle, doorId);
}

void* HookComputeSlowJackedPed(const void* vehicle, int doorId) {
    if (IsRightHandDrive(vehicle, variants::ActiveVariant(const_cast<void*>(vehicle)))) {
        doorId = SwapFrontDoor(doorId);
    }
    return g_origSlowJackedPed(vehicle, doorId);
}

bool HookGetNearestCarPassengerDoor(const void* ped, const void* vehicle, Vec3* outPos, int* outDoorId,
                                    bool checkOccupied, bool checkEnterable, bool checkRoom) {
    variants::Variant* variant = variants::ActiveVariant(const_cast<void*>(vehicle));
    variants::ScopedSwap swap(variant);
    const bool rhd = IsRightHandDrive(vehicle, variant);
    MirrorQueryScope mirror(rhd);

    bool ok = g_origNearestPassDoor(ped, vehicle, outPos, outDoorId, checkOccupied, checkEnterable, checkRoom);
    if (rhd && outDoorId) *outDoorId = SwapFrontDoor(*outDoorId);
    return ok;
}

bool HookGetNearestCarDoor(const void* ped, const void* vehicle, Vec3* outPos, int* doorId) {
    variants::Variant* variant = variants::ActiveVariant(const_cast<void*>(vehicle));
    variants::ScopedSwap swap(variant);
    const bool rhd = IsRightHandDrive(vehicle, variant);
    if (rhd && doorId) *doorId = SwapFrontDoor(*doorId);
    MirrorQueryScope mirror(rhd);

    bool ok = g_origNearestDoor(ped, vehicle, outPos, doorId);
    if (rhd && doorId) *doorId = SwapFrontDoor(*doorId);
    return ok;
}

int HookComputeTargetDoorOppositeToFlag(const void* self) {
    if (self) {
        bool asDriver = (Field<uint8_t>(const_cast<void*>(self), layout.enterCarFlags) & 1) != 0;
        void* veh = Field<void*>(const_cast<void*>(self), layout.enterCarVehicle);
        int targetDoor = Field<int>(const_cast<void*>(self), layout.enterCarTargetDoor);
        if (asDriver && IsRightHandDrive(veh, variants::ActiveVariant(veh))) {
            return targetDoor == kDoorFrontLeft ? kDoorFrontRight : 0;
        }
    }
    return g_origOppositeDoor(self);
}

void* HookCreateSubTask(void* self, int taskType, void* ped) {
    if (self && taskType == kTaskSimpleCarShuffle) {
        bool asDriver = (Field<uint8_t>(self, layout.enterCarFlags) & 1) != 0;
        void* veh = Field<void*>(self, layout.enterCarVehicle);
        int targetDoor = Field<int>(self, layout.enterCarTargetDoor);
        if (asDriver && targetDoor == kDoorFrontRight && IsRightHandDrive(veh, variants::ActiveVariant(veh))) {
            taskType = kTaskSimpleCarSetPedInAsDriver;
        }
    }
    return g_origCreateSubTask(self, taskType, ped);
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

template <typename T>
bool HookSym(T target, void* fn, T* original, const char* name) {
    if (!target) return false;
    bool ok = aml::Hook(reinterpret_cast<uintptr_t>(target), fn, reinterpret_cast<void**>(original));
    if (!ok) Log("vehicle_seats: hook %s failed", name);
    return ok;
}

}

void Init() {
    net::On("vdrive", OnDriveSide);
    net::OnReset(Reset);

    int ok = 0;
    ok += HookSym(api.PedSetPositionInCar, reinterpret_cast<void*>(&HookSetPedPositionInCar), &g_origSetPedPos, "SetPedPositionInCar");
    if (api.GetPositionToOpenCarDoor) {
        ok += HookSym(api.GetPositionToOpenCarDoor, reinterpret_cast<void*>(&HookGetPositionToOpenCarDoor), &g_origGetDoorPos, "GetPositionToOpenCarDoor");
    } else if (api.GetPositionToOpenCarDoorOut) {
        ok += HookSym(api.GetPositionToOpenCarDoorOut, reinterpret_cast<void*>(&HookGetPositionToOpenCarDoorOut), &g_origGetDoorPosOut, "GetPositionToOpenCarDoorOut");
    }
    ok += HookSym(api.ComputeDoorFlag, reinterpret_cast<void*>(&HookComputeDoorFlag), &g_origComputeDoorFlag, "ComputeDoorFlag");
    ok += HookSym(api.IsRoomForPedToLeaveCar, reinterpret_cast<void*>(&HookIsRoomForPedToLeaveCar), &g_origIsRoomToLeave, "IsRoomForPedToLeaveCar");
    ok += HookSym(api.ComputeTargetDoorToExit, reinterpret_cast<void*>(&HookComputeTargetDoorToExit), &g_origTargetDoorExit, "ComputeTargetDoorToExit");
    ok += HookSym(api.ComputeTargetDoorToEnterAsPassenger, reinterpret_cast<void*>(&HookComputeTargetDoorToEnterAsPassenger), &g_origTargetDoorPass, "ComputeTargetDoorToEnterAsPassenger");
    ok += HookSym(api.ComputePassengerIndexFromCarDoor, reinterpret_cast<void*>(&HookComputePassengerIndexFromCarDoor), &g_origPassIndexDoor, "ComputePassengerIndexFromCarDoor");
    ok += HookSym(api.ComputeSlowJackedPed, reinterpret_cast<void*>(&HookComputeSlowJackedPed), &g_origSlowJackedPed, "ComputeSlowJackedPed");
    ok += HookSym(api.GetNearestCarPassengerDoor, reinterpret_cast<void*>(&HookGetNearestCarPassengerDoor), &g_origNearestPassDoor, "GetNearestCarPassengerDoor");
    ok += HookSym(api.GetNearestCarDoor, reinterpret_cast<void*>(&HookGetNearestCarDoor), &g_origNearestDoor, "GetNearestCarDoor");
    ok += HookSym(api.EnterCarOppositeDoorFlag, reinterpret_cast<void*>(&HookComputeTargetDoorOppositeToFlag), &g_origOppositeDoor, "ComputeTargetDoorOppositeToFlag");
    ok += HookSym(api.EnterCarCreateSubTask, reinterpret_cast<void*>(&HookCreateSubTask), &g_origCreateSubTask, "CreateSubTask");
    Log("vehicle seat hooks: %d/12 installed", ok);
}

}
