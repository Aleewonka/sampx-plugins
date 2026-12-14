#pragma once
#include <cstdint>
#include <string>

struct RwStream;
struct RpClump;
struct RpAtomic;
struct RwFrame;
struct RwTexture;
struct RwTexDictionary;
struct RwMatrix;
struct RwV3d { float x, y, z; };
struct FxSystem;

namespace sx::gta {

constexpr int kMaxModels = 20000;

#if defined(__aarch64__)
inline uintptr_t kMiRefCount = 0x22;
inline uintptr_t kMiTxdIndex = 0x24;
inline uintptr_t kMiFlags = 0x2C;
inline uintptr_t kMiColModel = 0x30;
inline uintptr_t kMiDrawDistance = 0x38;
inline uintptr_t kMiRwObject = 0x40;
inline uintptr_t kDefVehMiStruct = 0xA0;
inline uintptr_t kDefPedVehicle = 0x798;
inline uintptr_t kDefEnterCarTargetDoor = 0x24;
constexpr size_t kColModelAlloc = 0x80;
constexpr uintptr_t kAtomicGeometry = 0x30;
constexpr uintptr_t kDefEntMatrix = 0x18;
constexpr uintptr_t kDefEntPlacement = 0x08;
constexpr uintptr_t kDefEntRwObject = 0x20;
constexpr uintptr_t kDefEntModel = 0x32;
constexpr uintptr_t kAltEntModel = 0x2E;
#else
inline uintptr_t kMiRefCount = 0x1E;
inline uintptr_t kMiTxdIndex = 0x20;
inline uintptr_t kMiFlags = 0x28;
inline uintptr_t kMiColModel = 0x2C;
inline uintptr_t kMiDrawDistance = 0x30;
inline uintptr_t kMiRwObject = 0x34;
inline uintptr_t kDefVehMiStruct = 0x78;
inline uintptr_t kDefPedVehicle = 0x590;
inline uintptr_t kDefEnterCarTargetDoor = 0x14;
constexpr size_t kColModelAlloc = 0x40;
constexpr uintptr_t kAtomicGeometry = 0x18;
constexpr uintptr_t kDefEntMatrix = 0x14;
constexpr uintptr_t kDefEntPlacement = 0x04;
constexpr uintptr_t kDefEntRwObject = 0x18;
constexpr uintptr_t kDefEntModel = 0x26;
constexpr uintptr_t kAltEntModel = 0x22;
#endif

constexpr uint16_t kMiOwnsColModel = 0x80;
constexpr uint16_t kMiColStreamedWithModel = 0x800;

inline size_t WeaponModelInfoSize() {
    constexpr size_t p = sizeof(void*);
    return (kMiRwObject + p + p + 4 + p - 1) & ~(p - 1);
}

using TextureFindCallback = RwTexture* (*)(const char* name);

struct Api {
    void (*GameProcess)() = nullptr;
    void** modelInfoPtrs = nullptr;

    void (*RequestModel)(int, int) = nullptr;
    void (*LoadAllRequestedModels)(bool) = nullptr;
    void (*RemoveModel)(int) = nullptr;

    int (*FindTxdSlot)(const char*) = nullptr;
    int (*AddTxdSlot)(const char*) = nullptr;
    int (*AddTxdSlotDb)(const char*, const char*, bool) = nullptr;
    bool (*LoadTxd)(int, const char*) = nullptr;
    void (*TxdAddRef)(int) = nullptr;
    void (*TxdRemoveRef)(int) = nullptr;
    void (*PushCurrentTxd)() = nullptr;
    void (*PopCurrentTxd)() = nullptr;
    void (*SetCurrentTxd)(int, const char*) = nullptr;
    void (*UseCommonVehicleTxd)() = nullptr;
    void (*StopCommonVehicleTxd)() = nullptr;

    void (*ClumpSetClump)(void*, RpClump*) = nullptr;
    void (*VehicleSetClump)(void*, RpClump*) = nullptr;
    void (*PedSetClump)(void*, RpClump*) = nullptr;
    void (*WeaponSetClump)(void*, RpClump*) = nullptr;
    void (*AtomicSetAtomic)(void*, RpAtomic*) = nullptr;
    void (*ClumpDeleteRwObject)(void*) = nullptr;
    void (*VehicleDeleteRwObject)(void*) = nullptr;
    void (*PedDeleteRwObject)(void*) = nullptr;
    void (*AtomicDeleteRwObject)(void*) = nullptr;

    void (*ColModelCtor)(void*) = nullptr;
    void (*LoadCol1)(unsigned char*, void*, const char*) = nullptr;
    void (*LoadCol2)(unsigned char*, unsigned, void*, const char*) = nullptr;
    void (*LoadCol3)(unsigned char*, unsigned, void*, const char*) = nullptr;
    void (*LoadCol4)(unsigned char*, unsigned, void*, const char*) = nullptr;
    void (*CollisionSetModelInfo)(void*) = nullptr;
    void (*SetColModel)(void*, void*, bool) = nullptr;
    void (*DeleteCollisionModel)(void*) = nullptr;

    RwStream* (*RwStreamOpen)(int, int, const void*) = nullptr;
    bool (*RwStreamClose)(RwStream*, void*) = nullptr;
    bool (*RwStreamFindChunk)(RwStream*, unsigned, unsigned*, unsigned*) = nullptr;
    RpClump* (*RpClumpStreamRead)(RwStream*) = nullptr;
    bool (*RpClumpDestroy)(RpClump*) = nullptr;
    RwTexDictionary* (*TexDictGtaStreamRead)(RwStream*) = nullptr;
    RwTexDictionary* (*TexDictStreamRead)(RwStream*) = nullptr;
    RwTexDictionary* (*TexDictGetCurrent)() = nullptr;
    RwTexDictionary* (*TexDictSetCurrent)(RwTexDictionary*) = nullptr;
    bool (*TexDictDestroy)(RwTexDictionary*) = nullptr;
    RwTexture* (*TexDictFindNamedTexture)(RwTexDictionary*, const char*) = nullptr;
    TextureFindCallback (*TextureGetFindCallBack)() = nullptr;
    int (*TextureSetFindCallBack)(TextureFindCallback) = nullptr;
    RpClump* (*RpClumpForAllAtomics)(RpClump*, RpAtomic* (*)(RpAtomic*, void*), void*) = nullptr;
    RpAtomic* (*RpAtomicClone)(RpAtomic*) = nullptr;
    RpAtomic* (*RpAtomicSetFrame)(RpAtomic*, RwFrame*) = nullptr;
    RwFrame* (*RwFrameCreate)() = nullptr;

    void* fxManager = nullptr;
    FxSystem* (*CreateFxSystem)(void*, const char*, RwV3d*, RwMatrix*, unsigned char) = nullptr;
    void (*FxPlay)(FxSystem*) = nullptr;
    void (*FxPlayAndKill)(FxSystem*) = nullptr;
    void (*FxKill)(FxSystem*) = nullptr;

    void* camera = nullptr;
    void (*CamShakeNoPos)(void*, float) = nullptr;

    void** vehiclePool = nullptr;
    void** pedPool = nullptr;
    void* (*GetVehicle)(int) = nullptr;
    void* (*GetPed)(int) = nullptr;
    void* (*FindPlayerPed)(int) = nullptr;
    void* (*FindPlayerVehicle)(int, bool) = nullptr;
    uintptr_t automobileVtable = 0;
    void (*AutomobileSetModelIndex)(void*, unsigned) = nullptr;
    void (*VehicleSetupRender)(void*) = nullptr;
    void (*VehicleResetAfterRender)(void*) = nullptr;
    void (*PedAddWeaponModel)(void*, int) = nullptr;
    void (*PedRemoveWeaponModel)(void*, int) = nullptr;
    void (*EntityDeleteRwObject)(void*) = nullptr;
    void (*WeaponFire)(void*, int, void*, int) = nullptr;
    uint8_t* vehicleAudioSettings = nullptr;

    void (*PedSetPositionInCar)(void*) = nullptr;
    Vec3 (*GetPositionToOpenCarDoor)(const void*, int) = nullptr;
    Vec3* (*GetPositionToOpenCarDoorOut)(Vec3*, const void*, int) = nullptr;
    int (*ComputeDoorFlag)(const void*, int, bool) = nullptr;
    bool (*IsRoomForPedToLeaveCar)(const void*, int, Vec3*) = nullptr;
    int (*ComputeTargetDoorToExit)(const void*, const void*) = nullptr;
    int (*ComputeTargetDoorToEnterAsPassenger)(const void*, int) = nullptr;
    int (*ComputePassengerIndexFromCarDoor)(const void*, int) = nullptr;
    void* (*ComputeSlowJackedPed)(const void*, int) = nullptr;
    bool (*GetNearestCarPassengerDoor)(const void*, const void*, Vec3*, int*, bool, bool, bool) = nullptr;
    bool (*GetNearestCarDoor)(const void*, const void*, Vec3*, int*) = nullptr;
    int (*EnterCarOppositeDoorFlag)(const void*) = nullptr;
    void* (*EnterCarCreateSubTask)(void*, int, void*) = nullptr;
};

struct Layout {
    uintptr_t entMatrix = kDefEntMatrix;
    uintptr_t entPlacement = kDefEntPlacement;
    uintptr_t entRwObject = kDefEntRwObject;
    uintptr_t entModel = kDefEntModel;
    uintptr_t matRight = 0x00;
    uintptr_t matPos = 0x30;
    uintptr_t poolByteMap = 0x04;
    uintptr_t poolSize = 0x08;
    size_t vehicleInfoSize = 0;
    size_t weaponInfoSize = 0;
    size_t audioSettingsSize = 0x24;
    uintptr_t vehMiStruct = kDefVehMiStruct;
    uintptr_t pedVehicle = kDefPedVehicle;
    uintptr_t enterCarVehicle = kDefEnterCarTargetDoor - 4 - sizeof(void*);
    uintptr_t enterCarFlags = kDefEnterCarTargetDoor - 4;
    uintptr_t enterCarTargetDoor = kDefEnterCarTargetDoor;
};

extern Layout layout;

extern Api api;

bool Init();
uintptr_t Sym(const std::string& name);
std::string Member(const char* cls, const char* name, const char* sig);

template <typename T>
T& Field(void* base, uintptr_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(base) + offset);
}

struct Vec3 { float x = 0, y = 0, z = 0; };

bool EntityPos(void* entity, Vec3& out);
bool CameraRight(Vec3& out);
int EntityModel(void* entity);
void* EntityRwObject(void* entity);
size_t VehicleInfoSize();
void CheckEntityLayout();

int AddTxdSlot(const char* name);

RwTexDictionary* ReadTexDictionary(const std::string& path);
RpClump* ReadClumpWithTextures(const std::string& dffPath, RwTexDictionary* dict, bool vehicle, void** col = nullptr);

inline void* ModelInfo(int model) {
    return api.modelInfoPtrs && model >= 0 && model < kMaxModels ? api.modelInfoPtrs[model] : nullptr;
}

inline Vec3* VehicleFrontSeatDummy(void* mi) {
    if (!mi || !layout.vehMiStruct) return nullptr;
    auto* vehStruct = Field<Vec3*>(mi, layout.vehMiStruct);
    return vehStruct ? vehStruct + 4 : nullptr;
}

}
