#include "natives.hpp"
#include "component.hpp"

#include <Server/Components/Pawn/Impl/pawn_natives.hpp>

#include <cstdio>
#include <string>

namespace {

using sx::omp::SampXComponent;

inline IPlayer* GetPlayer(SampXComponent* comp, int playerid) {
    if (!comp || !comp->Core()) return nullptr;
    return comp->Core()->getPlayers().get(playerid);
}

inline const char* AttachTypeStr(int attachtype) {
    static constexpr const char* kTypes[] = {"w", "p", "v", "o"};
    return kTypes[attachtype & 3];
}

} // namespace

PAWN_NATIVE(SampXNatives, SX_Send, int(int playerid, const std::string& line)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().Send(GetPlayer(comp, playerid), line) : 0;
}

PAWN_NATIVE(SampXNatives, SX_SendAll, void(const std::string& line)) {
    auto* comp = SampXComponent::Instance();
    if (comp && comp->Core()) {
        comp->Sessions().SendAll(comp->Core()->getPlayers(), line);
    }
}

PAWN_NATIVE(SampXNatives, SX_IsActive, bool(int playerid)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().IsActive(playerid) : false;
}

PAWN_NATIVE(SampXNatives, SX_GetClient, int(int playerid)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().GetClientType(playerid) : sx::omp::kClientNone;
}

PAWN_NATIVE(SampXNatives, SX_SetAssetURL, void(const std::string& url)) {
    if (auto* comp = SampXComponent::Instance()) {
        comp->Sessions().SetAssetUrl(url);
    }
}

PAWN_NATIVE(SampXNatives, SX_AddFile, int(const std::string& name, const std::string& version, int size)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().AddFile(name, version, size) : -1;
}

PAWN_NATIVE(SampXNatives, SX_AddCharModel, int(int baseid, int newid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return -1;
    if (comp->Models()) {
        comp->Models()->addCustomModel(ModelType::Skin, newid, baseid, StringView(dff), StringView(txd));
    }
    return comp->Sessions().AddModelEntry(sx::omp::kModelPed, baseid, dff, txd, true);
}

PAWN_NATIVE(SampXNatives, SX_AddSimpleModel, int(int virtualworld, int baseid, int newid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return -1;
    if (comp->Models()) {
        comp->Models()->addCustomModel(ModelType::Object, newid, baseid, StringView(dff), StringView(txd), virtualworld);
    }
    return comp->Sessions().AddModelEntry(sx::omp::kModelObject, baseid, dff, txd, true);
}

PAWN_NATIVE(SampXNatives, SX_AddCarrierSkin, int(int carrierid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().AddModelEntry(sx::omp::kModelPed, carrierid, dff, txd, false) : -1;
}

PAWN_NATIVE(SampXNatives, SX_AddCarrierObject, int(int carrierid, const std::string& dff, const std::string& txd, const std::string& col, float drawdist)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().AddModelEntry(sx::omp::kModelObject, carrierid, dff, txd, false, col, drawdist) : -1;
}

PAWN_NATIVE(SampXNatives, SX_AddWeaponModel, int(int weaponmodelid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().AddModelEntry(sx::omp::kModelWeapon, weaponmodelid, dff, txd, false) : -1;
}

PAWN_NATIVE(SampXNatives, SX_AddOptionalModel, int(int kind, int carrierid, const std::string& dff, const std::string& txd, const std::string& col, float drawdist)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().AddModelEntry(kind, carrierid, dff, txd, false, col, drawdist, true) : -1;
}

PAWN_NATIVE(SampXNatives, SX_EnableModel, int(int playerid, int index)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().EnableModel(GetPlayer(comp, playerid), index) : 0;
}

PAWN_NATIVE(SampXNatives, SX_DisableModel, int(int playerid, int index)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().DisableModel(GetPlayer(comp, playerid), index) : 0;
}

PAWN_NATIVE(SampXNatives, SX_AddCustomMapping, int(int carrierid, const std::string& name, const std::string& txd, float x, float y, float z, float rz, float drawdist)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return INVALID_OBJECT_ID;
    comp->Sessions().AddModelEntry(sx::omp::kModelObject, carrierid, name + ".dff", txd, false, name + ".col", drawdist);
    if (!comp->Objects()) return INVALID_OBJECT_ID;
    IObject* obj = comp->Objects()->create(carrierid, Vector3{x, y, z}, Vector3{0.0f, 0.0f, rz}, drawdist);
    return obj ? obj->getID() : INVALID_OBJECT_ID;
}

PAWN_NATIVE(SampXNatives, SX_AddVehicleModel, int(int carrierid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().AddModelEntry(sx::omp::kModelVehicle, carrierid, dff, txd, false) : -1;
}

PAWN_NATIVE(SampXNatives, SX_RegisterWeaponSound, int(int weaponid, const std::string& file, float range, float volume)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    if (!file.empty()) comp->Sessions().AddFile(file);
    char buf[192];
    std::snprintf(buf, sizeof(buf), "wsnd|%d|%s|%.1f|%.2f", weaponid, file.c_str(), range, volume);
    return comp->Sessions().AddSoundEntry(comp->Core()->getPlayers(), 0, weaponid, buf);
}

PAWN_NATIVE(SampXNatives, SX_RegisterWeaponSwap, int(int weaponid, int asweaponid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "wswap|%d|%d", weaponid, asweaponid);
    return comp->Sessions().AddSoundEntry(comp->Core()->getPlayers(), 1, weaponid, buf);
}

PAWN_NATIVE(SampXNatives, SX_RegisterEngineSound, int(int modelid, const std::string& file, float range, float volume, float minpitch, float maxpitch, bool muteoriginal)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    if (!file.empty()) comp->Sessions().AddFile(file);
    char buf[192];
    std::snprintf(buf, sizeof(buf), "vsnd|%d|%s|%.1f|%.2f|%.2f|%.2f|%d",
                  modelid, file.c_str(), range, volume, minpitch, maxpitch, muteoriginal ? 1 : 0);
    return comp->Sessions().AddSoundEntry(comp->Core()->getPlayers(), 2, modelid, buf);
}

PAWN_NATIVE(SampXNatives, SX_RegisterVehicleSwap, int(int modelid, int asmodelid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "vswap|%d|%d", modelid, asmodelid);
    return comp->Sessions().AddSoundEntry(comp->Core()->getPlayers(), 3, modelid, buf);
}

PAWN_NATIVE(SampXNatives, SX_AddVehicleVariant, int(const std::string& name, int basemodelid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    return comp->Sessions().AddVehicleVariant(comp->Core()->getPlayers(), name, basemodelid, dff, txd);
}

PAWN_NATIVE(SampXNatives, SX_SetVehicleVariant, int(int vehicleid, const std::string& name)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    return comp->Sessions().SetVehicleVariant(comp->Core()->getPlayers(), vehicleid, name);
}

PAWN_NATIVE(SampXNatives, SX_ResetVehicleVariant, int(int vehicleid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    return comp->Sessions().SetVehicleVariant(comp->Core()->getPlayers(), vehicleid, "");
}

PAWN_NATIVE(SampXNatives, SX_CreateVehicleVariant, int(const std::string& name, int modelid, float x, float y, float z, float angle, int color1, int color2, int respawn_delay, int addsiren)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core() || !comp->Vehicles()) return INVALID_VEHICLE_ID;
    IVehicle* veh = comp->Vehicles()->create(false, modelid, Vector3{x, y, z}, angle, color1, color2, Seconds(respawn_delay), addsiren != 0);
    if (!veh) return INVALID_VEHICLE_ID;
    const int vehicleid = veh->getID();
    comp->Sessions().SetVehicleVariant(comp->Core()->getPlayers(), vehicleid, name);
    return vehicleid;
}

PAWN_NATIVE(SampXNatives, SX_AddCustomVehicle, int(int customid, int basemodelid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    const std::string name = "cv" + std::to_string(customid);
    return comp->Sessions().AddVehicleVariant(comp->Core()->getPlayers(), name, basemodelid, dff, txd);
}

PAWN_NATIVE(SampXNatives, SX_CreateCustomVehicle, int(int customid, float x, float y, float z, float angle, int color1, int color2, int respawn_delay, int addsiren)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core() || !comp->Vehicles()) return INVALID_VEHICLE_ID;
    const std::string name = "cv" + std::to_string(customid);
    const int baseModel = comp->Sessions().FindVariantBaseModel(name);
    if (baseModel == 0) return INVALID_VEHICLE_ID;
    IVehicle* veh = comp->Vehicles()->create(false, baseModel, Vector3{x, y, z}, angle, color1, color2, Seconds(respawn_delay), addsiren != 0);
    if (!veh) return INVALID_VEHICLE_ID;
    const int vehicleid = veh->getID();
    comp->Sessions().SetVehicleVariant(comp->Core()->getPlayers(), vehicleid, name);
    return vehicleid;
}

PAWN_NATIVE(SampXNatives, SX_SetVehicleCustomModel, int(int vehicleid, int customid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    const std::string name = (customid > 0) ? ("cv" + std::to_string(customid)) : "";
    return comp->Sessions().SetVehicleVariant(comp->Core()->getPlayers(), vehicleid, name);
}

PAWN_NATIVE(SampXNatives, SX_GetVehicleCustomModel, int(int vehicleid)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().GetVehicleCustomModel(vehicleid) : 0;
}

PAWN_NATIVE(SampXNatives, SX_GetVehicleModelEx, int(int vehicleid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    const int custom = comp->Sessions().GetVehicleCustomModel(vehicleid);
    if (custom > 0) return custom;
    if (!comp->Vehicles()) return 0;
    IVehicle* veh = comp->Vehicles()->get(vehicleid);
    return veh ? veh->getModel() : 0;
}

PAWN_NATIVE(SampXNatives, SX_SetVehicleDriveSide, int(int modelid, int side)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    return comp->Sessions().SetVehicleDriveSide(comp->Core()->getPlayers(), modelid, side);
}

PAWN_NATIVE(SampXNatives, SX_SetVehicleVariantDriveSide, int(const std::string& name, int side)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    return comp->Sessions().SetVehicleVariantDriveSide(comp->Core()->getPlayers(), name, side);
}

PAWN_NATIVE(SampXNatives, SX_SetCustomVehicleDriveSide, int(int customid, int side)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core() || customid <= 0) return 0;
    return comp->Sessions().SetVehicleVariantDriveSide(comp->Core()->getPlayers(), "cv" + std::to_string(customid), side);
}

PAWN_NATIVE(SampXNatives, SX_FindWeaponSkin, int(const std::string& name)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().FindWeaponSkin(name) : -1;
}

PAWN_NATIVE(SampXNatives, SX_AddWeaponSkin, int(const std::string& name, int weaponmodelid, const std::string& dff, const std::string& txd)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    return comp->Sessions().AddWeaponSkin(comp->Core()->getPlayers(), name, weaponmodelid, dff, txd);
}

PAWN_NATIVE(SampXNatives, SX_SetPlayerWeaponSkin, int(int playerid, const std::string& name)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    return comp->Sessions().SetPlayerWeaponSkin(comp->Core()->getPlayers(), playerid, name);
}

PAWN_NATIVE(SampXNatives, SX_ResetPlayerWeaponSkin, int(int playerid, int weaponmodelid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return 0;
    return comp->Sessions().ResetPlayerWeaponSkin(comp->Core()->getPlayers(), playerid, weaponmodelid);
}

PAWN_NATIVE(SampXNatives, SX_HasPlayerWeaponSkin, bool(int playerid, const std::string& name)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().HasPlayerWeaponSkin(playerid, name) : false;
}

PAWN_NATIVE(SampXNatives, SX_RegisterVehicleHandling, int(int modelid, int asmodelid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "vhand|%d|%d", modelid, asmodelid);
    return comp->Sessions().AddSoundEntry(comp->Core()->getPlayers(), 5, modelid, buf);
}

PAWN_NATIVE(SampXNatives, SX_RegisterObjectAnim, int(int modelid, const std::string& ifp, const std::string& anim, bool loop)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return -1;
    comp->Sessions().RegisterIFP(ifp);
    char buf[192];
    std::snprintf(buf, sizeof(buf), "objanim|%d|%s|%s|%d", modelid, ifp.c_str(), anim.c_str(), loop ? 1 : 0);
    return comp->Sessions().AddSoundEntry(comp->Core()->getPlayers(), 4, modelid, buf);
}

PAWN_NATIVE(SampXNatives, SX_RegisterIFP, int(const std::string& file)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().RegisterIFP(file) : -1;
}

PAWN_NATIVE(SampXNatives, SX_SetDefaultTimecyc, void(const std::string& file)) {
    if (auto* comp = SampXComponent::Instance()) {
        comp->Sessions().SetDefaultTimecyc(file);
    }
}

PAWN_NATIVE(SampXNatives, SX_SetTimecyc, int(int playerid, const std::string& file)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[128];
    std::snprintf(buf, sizeof(buf), "tcyc|%s", file.c_str());
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_PlaySound, int(int playerid, int handle, const std::string& file, float x, float y, float z, float range, float volume, bool loop)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[256];
    std::snprintf(buf, sizeof(buf), "sfx|%d|%s|w|-1|%.3f|%.3f|%.3f|%.1f|%.2f|%d",
                  handle, file.c_str(), x, y, z, range, volume, loop ? 1 : 0);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_PlaySoundAttached, int(int playerid, int handle, const std::string& file, int attachtype, int targetid, float range, float volume, bool loop, float ox, float oy, float oz)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[256];
    std::snprintf(buf, sizeof(buf), "sfx|%d|%s|%s|%d|%.3f|%.3f|%.3f|%.1f|%.2f|%d",
                  handle, file.c_str(), AttachTypeStr(attachtype), targetid, ox, oy, oz, range, volume, loop ? 1 : 0);
    if (!comp->Sessions().Send(GetPlayer(comp, playerid), buf)) return 0;
    comp->Sessions().TrackAdd(playerid, handle, attachtype & 3, targetid, loop ? 0 : 30000, Time::now());
    return 1;
}

PAWN_NATIVE(SampXNatives, SX_StopSound, int(int playerid, int handle)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "sfxstop|%d", handle);
    comp->Sessions().TrackRemove(playerid, handle);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_CreateEffect, int(int playerid, int handle, const std::string& name, float x, float y, float z, int duration)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[192];
    std::snprintf(buf, sizeof(buf), "fx|%d|%s|w|-1|%.3f|%.3f|%.3f|%d", handle, name.c_str(), x, y, z, duration);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_AttachEffect, int(int playerid, int handle, const std::string& name, int attachtype, int targetid, float ox, float oy, float oz, int duration)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[192];
    std::snprintf(buf, sizeof(buf), "fx|%d|%s|%s|%d|%.3f|%.3f|%.3f|%d",
                  handle, name.c_str(), AttachTypeStr(attachtype), targetid, ox, oy, oz, duration);
    if (!comp->Sessions().Send(GetPlayer(comp, playerid), buf)) return 0;
    const int trackMs = (duration < 0) ? 0 : ((duration == 0) ? 5000 : duration);
    comp->Sessions().TrackAdd(playerid, handle, attachtype & 3, targetid, trackMs, Time::now());
    return 1;
}

PAWN_NATIVE(SampXNatives, SX_StopEffect, int(int playerid, int handle)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "fxstop|%d", handle);
    comp->Sessions().TrackRemove(playerid, handle);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_SetPostFX, int(int playerid, const std::string& name, int enable)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[96];
    std::snprintf(buf, sizeof(buf), "postfx|%s|%d", name.c_str(), enable);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_ShakeCamera, int(int playerid, float force)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "shake|%.3f", force);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_PlayAnim, int(int forplayerid, int targetid, const std::string& ifp, const std::string& anim, bool loop, bool partial, float delta)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[192];
    std::snprintf(buf, sizeof(buf), "anim|%d|%s|%s|%d|%d|%.2f",
                  targetid, ifp.c_str(), anim.c_str(), loop ? 1 : 0, partial ? 1 : 0, delta);
    return comp->Sessions().Send(GetPlayer(comp, forplayerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_PlayAnimForAll, void(int targetid, const std::string& ifp, const std::string& anim, bool loop, bool partial, float delta)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return;
    char buf[192];
    std::snprintf(buf, sizeof(buf), "anim|%d|%s|%s|%d|%d|%.2f",
                  targetid, ifp.c_str(), anim.c_str(), loop ? 1 : 0, partial ? 1 : 0, delta);
    comp->Sessions().SendAll(comp->Core()->getPlayers(), buf);
}

PAWN_NATIVE(SampXNatives, SX_StopAnimForAll, void(int targetid)) {
    auto* comp = SampXComponent::Instance();
    if (!comp || !comp->Core()) return;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "animstop|%d", targetid);
    comp->Sessions().SendAll(comp->Core()->getPlayers(), buf);
}

PAWN_NATIVE(SampXNatives, SX_UICreate, int(int playerid, int id, int parent, const std::string& type, const std::string& props)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    std::string line = "ui+|" + std::to_string(id) + "|" + std::to_string(parent) + "|" + type;
    if (!props.empty()) {
        line += "|";
        line += props;
    }
    return comp->Sessions().Send(GetPlayer(comp, playerid), line);
}

PAWN_NATIVE(SampXNatives, SX_UISet, int(int playerid, int id, const std::string& props)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    std::string line = "ui=|" + std::to_string(id) + "|" + props;
    return comp->Sessions().Send(GetPlayer(comp, playerid), line);
}

PAWN_NATIVE(SampXNatives, SX_UIDestroy, int(int playerid, int id)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "ui-|%d", id);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_UIFade, int(int playerid, int id, float alpha, int ms)) {
    auto* comp = SampXComponent::Instance();
    if (!comp) return 0;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "uifade|%d|%.2f|%d", id, alpha, ms);
    return comp->Sessions().Send(GetPlayer(comp, playerid), buf);
}

PAWN_NATIVE(SampXNatives, SX_UIClear, int(int playerid)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().Send(GetPlayer(comp, playerid), "uiclear") : 0;
}

PAWN_NATIVE(SampXNatives, SX_UICursor, int(int playerid, bool toggle)) {
    auto* comp = SampXComponent::Instance();
    return comp ? comp->Sessions().Send(GetPlayer(comp, playerid), toggle ? "uicursor|1" : "uicursor|0") : 0;
}
