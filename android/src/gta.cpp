#include "gta.h"
#include "aml.h"
#include "util.h"

namespace sx::gta {

Api api;
Layout layout;

namespace {

constexpr const char* kLib = "libGTASA.so";
int g_missing = 0;

template <typename T>
void Bind(T& out, const std::string& name, bool required = true) {
    out = reinterpret_cast<T>(Sym(name));
    if (!out && required) {
        ++g_missing;
        Log("libGTASA: missing %s", name.c_str());
    }
}

template <typename T>
void BindAny(T& out, std::initializer_list<std::string> names) {
    for (const auto& n : names) {
        out = reinterpret_cast<T>(Sym(n));
        if (out) return;
    }
    ++g_missing;
    Log("libGTASA: missing %s", names.begin()->c_str());
}

}

uintptr_t Sym(const std::string& name) {
    return aml::Sym(kLib, name.c_str());
}

std::string Member(const char* cls, const char* name, const char* sig) {
    std::string c(cls), n(name);
    return "_ZN" + std::to_string(c.size()) + c + std::to_string(n.size()) + n + sig;
}

bool Init() {
    if (!aml::LibBase(kLib)) return false;
    g_missing = 0;

    Bind(api.GameProcess, Member("CGame", "Process", "Ev"));
    Bind(api.modelInfoPtrs, Member("CModelInfo", "ms_modelInfoPtrs", "E"));

    Bind(api.RequestModel, Member("CStreaming", "RequestModel", "Eii"));
    Bind(api.LoadAllRequestedModels, Member("CStreaming", "LoadAllRequestedModels", "Eb"));
    Bind(api.RemoveModel, Member("CStreaming", "RemoveModel", "Ei"));

    Bind(api.FindTxdSlot, Member("CTxdStore", "FindTxdSlot", "EPKc"));
    Bind(api.AddTxdSlot, Member("CTxdStore", "AddTxdSlot", "EPKc"), false);
    Bind(api.AddTxdSlotDb, Member("CTxdStore", "AddTxdSlot", "EPKcS1_b"), false);
    if (!api.AddTxdSlot && !api.AddTxdSlotDb) Log("libGTASA: missing CTxdStore::AddTxdSlot");
    Bind(api.LoadTxd, Member("CTxdStore", "LoadTxd", "EiPKc"));
    Bind(api.TxdAddRef, Member("CTxdStore", "AddRef", "Ei"));
    Bind(api.TxdRemoveRef, Member("CTxdStore", "RemoveRef", "Ei"));
    Bind(api.PushCurrentTxd, Member("CTxdStore", "PushCurrentTxd", "Ev"));
    Bind(api.PopCurrentTxd, Member("CTxdStore", "PopCurrentTxd", "Ev"));
    Bind(api.SetCurrentTxd, Member("CTxdStore", "SetCurrentTxd", "Ei"));
    Bind(api.UseCommonVehicleTxd, Member("CVehicleModelInfo", "UseCommonVehicleTexDicationary", "Ev"));
    Bind(api.StopCommonVehicleTxd, Member("CVehicleModelInfo", "StopUsingCommonVehicleTexDicationary", "Ev"));

    Bind(api.ClumpSetClump, Member("CClumpModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.VehicleSetClump, Member("CVehicleModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.PedSetClump, Member("CPedModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.WeaponSetClump, Member("CWeaponModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.AtomicSetAtomic, Member("CAtomicModelInfo", "SetAtomic", "EP8RpAtomic"));
    Bind(api.ClumpDeleteRwObject, Member("CClumpModelInfo", "DeleteRwObject", "Ev"));
    Bind(api.VehicleDeleteRwObject, Member("CVehicleModelInfo", "DeleteRwObject", "Ev"), false);
    Bind(api.PedDeleteRwObject, Member("CPedModelInfo", "DeleteRwObject", "Ev"), false);
    Bind(api.AtomicDeleteRwObject, Member("CAtomicModelInfo", "DeleteRwObject", "Ev"));

    BindAny(api.ColModelCtor, {"_ZN9CColModelC1Ev", "_ZN9CColModelC2Ev"});
    Bind(api.LoadCol1, Member("CFileLoader", "LoadCollisionModel", "EPhR9CColModel"));
    Bind(api.LoadCol2, Member("CFileLoader", "LoadCollisionModelVer2", "EPhjR9CColModelPKc"));
    Bind(api.LoadCol3, Member("CFileLoader", "LoadCollisionModelVer3", "EPhjR9CColModelPKc"));
    Bind(api.LoadCol4, Member("CFileLoader", "LoadCollisionModelVer4", "EPvjR9CColModelPKc"), false);
    if (!api.LoadCol4) Bind(api.LoadCol4, Member("CFileLoader", "LoadCollisionModelVer4", "EPhjR9CColModelPKc"));

    BindAny(api.RwStreamOpen, {"RwStreamOpen", "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv"});
    BindAny(api.RwStreamClose, {"RwStreamClose", "_Z13RwStreamCloseP8RwStreamPv"});
    BindAny(api.RwStreamFindChunk, {"RwStreamFindChunk", "_Z17RwStreamFindChunkP8RwStreamjPjS1_"});
    BindAny(api.RpClumpStreamRead, {"RpClumpStreamRead", "_Z17RpClumpStreamReadP8RwStream"});
    BindAny(api.RpClumpDestroy, {"RpClumpDestroy", "_Z14RpClumpDestroyP7RpClump"});
    BindAny(api.RpClumpForAllAtomics, {"RpClumpForAllAtomics", "_Z20RpClumpForAllAtomicsP7RpClumpPFP8RpAtomicS2_PvES3_"});
    BindAny(api.RpAtomicClone, {"RpAtomicClone", "_Z13RpAtomicCloneP8RpAtomic"});
    BindAny(api.RpAtomicSetFrame, {"RpAtomicSetFrame", "_Z16RpAtomicSetFrameP8RpAtomicP7RwFrame"});
    BindAny(api.RwFrameCreate, {"RwFrameCreate", "_Z13RwFrameCreatev"});

    Bind(api.fxManager, "g_fxMan");
    BindAny(api.CreateFxSystem, {
        Member("FxManager_c", "CreateFxSystem", "EPcP5RwV3dP11RwMatrixTagh"),
        Member("FxManager_c", "CreateFxSystem", "EPKcP5RwV3dP11RwMatrixTagh"),
        Member("FxManager_c", "CreateFxSystem", "EPcP5RwV3dP11RwMatrixTagb"),
    });
    Bind(api.FxPlay, Member("FxSystem_c", "Play", "Ev"));
    Bind(api.FxPlayAndKill, Member("FxSystem_c", "PlayAndKill", "Ev"));
    Bind(api.FxKill, Member("FxSystem_c", "Kill", "Ev"));

    Bind(api.camera, "TheCamera");
    Bind(api.CamShakeNoPos, "_Z13CamShakeNoPosP7CCameraf");

    Bind(api.vehiclePool, Member("CPools", "ms_pVehiclePool", "E"));
    Bind(api.pedPool, Member("CPools", "ms_pPedPool", "E"));
    Bind(api.GetVehicle, Member("CPools", "GetVehicle", "Ei"));
    Bind(api.GetPed, Member("CPools", "GetPed", "Ei"));
    Bind(api.FindPlayerPed, "_Z13FindPlayerPedi");
    BindAny(api.FindPlayerVehicle, {"_Z17FindPlayerVehicleib", "_Z17FindPlayerVehicleii"});
    api.automobileVtable = Sym("_ZTV11CAutomobile");
    if (api.automobileVtable) api.automobileVtable += 2 * sizeof(void*);
    Bind(api.AutomobileSetModelIndex, Member("CAutomobile", "SetModelIndex", "Ej"));
    Bind(api.VehicleSetupRender, Member("CVehicle", "SetupRender", "Ev"));
    Bind(api.VehicleResetAfterRender, Member("CVehicle", "ResetAfterRender", "Ev"));
    Bind(api.PedAddWeaponModel, Member("CPed", "AddWeaponModel", "Ei"));
    Bind(api.PedRemoveWeaponModel, Member("CPed", "RemoveWeaponModel", "Ei"));
    Bind(api.EntityDeleteRwObject, Member("CEntity", "DeleteRwObject", "Ev"));
    BindAny(api.WeaponFire, {
        Member("CAEWeaponAudioEntity", "WeaponFire", "E11eWeaponTypeP9CPhysicali"),
        Member("CAEWeaponAudioEntity", "WeaponFire", "EiP9CPhysicali"),
    });
    api.vehicleAudioSettings = reinterpret_cast<uint8_t*>(Sym("gVehicleAudioSettings"));

    layout.entMatrix = aml::CfgInt("gta", "entity_matrix", kDefEntMatrix);
    layout.entPlacement = aml::CfgInt("gta", "entity_placement", kDefEntPlacement);
    layout.entRwObject = aml::CfgInt("gta", "entity_rwobject", kDefEntRwObject);
    layout.entModel = aml::CfgInt("gta", "entity_model", kDefEntModel);
    layout.matPos = aml::CfgInt("gta", "matrix_pos", 0x30);
    layout.vehicleInfoSize = aml::CfgInt("gta", "vehicle_info_size", 0);
    layout.weaponInfoSize = aml::CfgInt("gta", "weapon_info_size", 0x28);
    layout.audioSettingsSize = aml::CfgInt("gta", "audio_settings_size", 0x24);

    Log("libGTASA symbols resolved, %d missing", g_missing);
    return api.GameProcess != nullptr;
}

int AddTxdSlot(const char* name) {
    if (api.AddTxdSlotDb) return api.AddTxdSlotDb(name, nullptr, false);
    return api.AddTxdSlot ? api.AddTxdSlot(name) : -1;
}

bool EntityPos(void* entity, Vec3& out) {
    if (!entity) return false;
    auto* matrix = Field<uint8_t*>(entity, layout.entMatrix);
    const float* p = matrix ? reinterpret_cast<const float*>(matrix + layout.matPos)
                            : reinterpret_cast<const float*>(static_cast<uint8_t*>(entity) + layout.entPlacement);
    out = {p[0], p[1], p[2]};
    return true;
}

bool CameraRight(Vec3& out) {
    if (!api.camera) return false;
    auto* matrix = Field<uint8_t*>(api.camera, layout.entMatrix);
    if (!matrix) return false;
    const float* r = reinterpret_cast<const float*>(matrix + layout.matRight);
    out = {r[0], r[1], r[2]};
    return true;
}

int EntityModel(void* entity) {
    return entity ? Field<uint16_t>(entity, layout.entModel) : -1;
}

void* EntityRwObject(void* entity) {
    return entity ? Field<void*>(entity, layout.entRwObject) : nullptr;
}

size_t VehicleInfoSize() {
    if (layout.vehicleInfoSize) return layout.vehicleInfoSize;
    size_t stride = 0;
    for (int m = 400; m < 410; ++m) {
        auto a = reinterpret_cast<uintptr_t>(ModelInfo(m));
        auto b = reinterpret_cast<uintptr_t>(ModelInfo(m + 1));
        if (!a || !b || b <= a) continue;
        size_t d = b - a;
        if (!stride || d < stride) stride = d;
    }
    if (stride < 0x200 || stride > 0x1000) {
        Log("vehicle model info size unknown (%u), set vehicle_info_size in [gta]", static_cast<unsigned>(stride));
        return 0;
    }
    layout.vehicleInfoSize = stride;
    Log("vehicle model info size 0x%X", static_cast<unsigned>(stride));
    return stride;
}

}
