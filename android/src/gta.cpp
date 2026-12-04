#include "gta.h"
#include "aml.h"
#include "util.h"

namespace sx::gta {

Api api;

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
    Bind(api.AddTxdSlot, Member("CTxdStore", "AddTxdSlot", "EPKc"));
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

    Bind(api.RwStreamOpen, "RwStreamOpen");
    Bind(api.RwStreamClose, "RwStreamClose");
    Bind(api.RwStreamFindChunk, "RwStreamFindChunk");
    Bind(api.RpClumpStreamRead, "RpClumpStreamRead");
    Bind(api.RpClumpDestroy, "RpClumpDestroy");
    Bind(api.RpClumpForAllAtomics, "RpClumpForAllAtomics");
    Bind(api.RpAtomicClone, "RpAtomicClone");
    Bind(api.RpAtomicSetFrame, "RpAtomicSetFrame");
    Bind(api.RwFrameCreate, "RwFrameCreate");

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

    Log("libGTASA symbols resolved, %d missing", g_missing);
    return api.GameProcess != nullptr;
}

}
