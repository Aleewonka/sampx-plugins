#pragma once
#include <cstdint>
#include <string>

struct RwStream;
struct RpClump;
struct RpAtomic;
struct RwFrame;
struct RwMatrix;
struct RwV3d { float x, y, z; };
struct FxSystem;

namespace sx::gta {

constexpr int kMaxModels = 20000;
constexpr uintptr_t kMiRefCount = 0x08;
constexpr uintptr_t kMiTxdIndex = 0x0A;
constexpr uintptr_t kMiColModel = 0x14;
constexpr uintptr_t kMiDrawDistance = 0x18;
constexpr uintptr_t kMiRwObject = 0x1C;
constexpr size_t kColModelAlloc = 0x40;

struct Api {
    void (*GameProcess)() = nullptr;
    void** modelInfoPtrs = nullptr;

    void (*RequestModel)(int, int) = nullptr;
    void (*LoadAllRequestedModels)(bool) = nullptr;
    void (*RemoveModel)(int) = nullptr;

    int (*FindTxdSlot)(const char*) = nullptr;
    int (*AddTxdSlot)(const char*) = nullptr;
    bool (*LoadTxd)(int, const char*) = nullptr;
    void (*TxdAddRef)(int) = nullptr;
    void (*TxdRemoveRef)(int) = nullptr;
    void (*PushCurrentTxd)() = nullptr;
    void (*PopCurrentTxd)() = nullptr;
    void (*SetCurrentTxd)(int) = nullptr;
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
    void (*LoadCol1)(unsigned char*, void*) = nullptr;
    void (*LoadCol2)(unsigned char*, unsigned, void*, const char*) = nullptr;
    void (*LoadCol3)(unsigned char*, unsigned, void*, const char*) = nullptr;
    void (*LoadCol4)(unsigned char*, unsigned, void*, const char*) = nullptr;

    RwStream* (*RwStreamOpen)(int, int, const void*) = nullptr;
    bool (*RwStreamClose)(RwStream*, void*) = nullptr;
    bool (*RwStreamFindChunk)(RwStream*, unsigned, unsigned*, unsigned*) = nullptr;
    RpClump* (*RpClumpStreamRead)(RwStream*) = nullptr;
    bool (*RpClumpDestroy)(RpClump*) = nullptr;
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
};

extern Api api;

bool Init();
uintptr_t Sym(const std::string& name);
std::string Member(const char* cls, const char* name, const char* sig);

template <typename T>
T& Field(void* base, uintptr_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(base) + offset);
}

inline void* ModelInfo(int model) {
    return api.modelInfoPtrs && model >= 0 && model < kMaxModels ? api.modelInfoPtrs[model] : nullptr;
}

}
