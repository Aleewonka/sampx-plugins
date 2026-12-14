#if defined _sampx_included
    #endinput
#endif
#define _sampx_included

#define SX_PROTOCOL             1

#define SX_CLIENT_NONE          0
#define SX_CLIENT_037R1         1
#define SX_CLIENT_03DL          2
#define SX_CLIENT_ANDROID       3

#define SX_MODEL_PED            0
#define SX_MODEL_VEHICLE        1
#define SX_MODEL_OBJECT         2
#define SX_MODEL_WEAPON         3

#define SX_ATTACH_WORLD         0
#define SX_ATTACH_PLAYER        1
#define SX_ATTACH_VEHICLE       2
#define SX_ATTACH_OBJECT        3

#define SX_DRIVE_AUTO           0
#define SX_DRIVE_LHD            1
#define SX_DRIVE_RHD            2

forward SX_OnPlayerReady(playerid, client);
forward SX_OnPlayerUIClick(playerid, elementid);
forward SX_OnPlayerFileStatus(playerid, const file[], success);

#if defined _INC_open_mp || defined SAMPX_OMP

native SX_Send(playerid, const line[]);
native SX_SendAll(const line[]);
native bool:SX_IsActive(playerid);
native SX_GetClient(playerid);
native SX_SetAssetURL(const url[]);
native SX_AddFile(const name[], const version[] = "1", size = 0);
native SX_AddCharModel(baseid, newid, const dff[], const txd[]);
native SX_AddSimpleModel(virtualworld, baseid, newid, const dff[], const txd[]);
native SX_AddCarrierSkin(carrierid, const dff[], const txd[]);
native SX_AddCarrierObject(carrierid, const dff[], const txd[], const col[] = "", Float:drawdist = 0.0);
native SX_AddWeaponModel(weaponmodelid, const dff[], const txd[]);
native SX_AddOptionalModel(kind, carrierid, const dff[], const txd[], const col[] = "", Float:drawdist = 0.0);
native SX_EnableModel(playerid, index);
native SX_DisableModel(playerid, index);
native SX_AddCustomMapping(carrierid, const name[], const txd[], Float:x, Float:y, Float:z, Float:rz = 0.0, Float:drawdist = 300.0);
native SX_AddVehicleModel(carrierid, const dff[], const txd[]);
native SX_RegisterWeaponSound(weaponid, const file[], Float:range = 60.0, Float:volume = 1.0);
native SX_RegisterWeaponSwap(weaponid, asweaponid);
native SX_RegisterEngineSound(modelid, const file[], Float:range = 50.0, Float:volume = 1.0, Float:minpitch = 0.6, Float:maxpitch = 1.8, bool:muteoriginal = true);
native SX_RegisterVehicleSwap(modelid, asmodelid);
native SX_AddVehicleVariant(const name[], basemodelid, const dff[], const txd[]);
native SX_SetVehicleVariant(vehicleid, const name[]);
native SX_ResetVehicleVariant(vehicleid);
native SX_CreateVehicleVariant(const name[], modelid, Float:x, Float:y, Float:z, Float:angle, color1, color2, respawn_delay, addsiren = 0);
native SX_AddCustomVehicle(customid, basemodelid, const dff[], const txd[]);
native SX_CreateCustomVehicle(customid, Float:x, Float:y, Float:z, Float:angle, color1, color2, respawn_delay, addsiren = 0);
native SX_SetVehicleCustomModel(vehicleid, customid);
native SX_GetVehicleCustomModel(vehicleid);
native SX_GetVehicleModelEx(vehicleid);
native SX_SetVehicleDriveSide(modelid, side);
native SX_SetVehicleVariantDriveSide(const name[], side);
native SX_SetCustomVehicleDriveSide(customid, side);
native SX_FindWeaponSkin(const name[]);
native SX_AddWeaponSkin(const name[], weaponmodelid, const dff[], const txd[]);
native SX_SetPlayerWeaponSkin(playerid, const name[]);
native SX_ResetPlayerWeaponSkin(playerid, weaponmodelid);
native bool:SX_HasPlayerWeaponSkin(playerid, const name[]);
native SX_RegisterVehicleHandling(modelid, asmodelid);
native SX_RegisterObjectAnim(modelid, const ifp[], const anim[], bool:loop = true);
native SX_RegisterIFP(const file[]);
native SX_SetDefaultTimecyc(const file[]);
native SX_SetTimecyc(playerid, const file[]);
native SX_PlaySound(playerid, handle, const file[], Float:x = 0.0, Float:y = 0.0, Float:z = 0.0, Float:range = 0.0, Float:volume = 1.0, bool:loop = false);
native SX_PlaySoundAttached(playerid, handle, const file[], attachtype, targetid, Float:range = 30.0, Float:volume = 1.0, bool:loop = false, Float:ox = 0.0, Float:oy = 0.0, Float:oz = 0.0);
native SX_StopSound(playerid, handle);
native SX_CreateEffect(playerid, handle, const name[], Float:x, Float:y, Float:z, duration = 0);
native SX_AttachEffect(playerid, handle, const name[], attachtype, targetid, Float:ox = 0.0, Float:oy = 0.0, Float:oz = 0.0, duration = -1);
native SX_StopEffect(playerid, handle);
native SX_SetPostFX(playerid, const name[], enable);
native SX_ShakeCamera(playerid, Float:force);
native SX_PlayAnim(forplayerid, targetid, const ifp[], const anim[], bool:loop = false, bool:partial = false, Float:delta = 4.0);
native SX_PlayAnimForAll(targetid, const ifp[], const anim[], bool:loop = false, bool:partial = false, Float:delta = 4.0);
native SX_StopAnimForAll(targetid);
native SX_UICreate(playerid, id, parent, const type[], const props[] = "");
native SX_UISet(playerid, id, const props[]);
native SX_UIDestroy(playerid, id);
native SX_UIFade(playerid, id, Float:alpha, ms);
native SX_UIClear(playerid);
native SX_UICursor(playerid, bool:toggle);

stock SX_ProcessCommand(playerid, const cmdtext[])
{
    #pragma unused playerid, cmdtext
    return 0;
}

#else

#if !defined SX_NO_RAKNET
    #if !defined _pawnraknet_included && !defined PAWNRAKNET_INCLUDE_VERSION
        #error sampx.inc requires Pawn.RakNet to be included first, or define SX_NO_RAKNET
    #endif
#endif

#define SX_CHUNK                120
#define SX_LINE                 512

#if !defined SX_MAX_FILES
    #define SX_MAX_FILES        256
#endif
#if !defined SX_MAX_MODELS
    #define SX_MAX_MODELS       128
#endif
#if !defined SX_MAX_SOUNDS
    #define SX_MAX_SOUNDS       64
#endif
#if !defined SX_MAX_VARIANTS
    #define SX_MAX_VARIANTS     64
#endif
#if !defined SX_MAX_WEAPON_SKINS
    #define SX_MAX_WEAPON_SKINS 16
#endif
#if !defined SX_MAX_IFP
    #define SX_MAX_IFP          32
#endif
#if !defined SX_MAX_TRACK
    #define SX_MAX_TRACK        16
#endif
#if !defined SX_MAX_HINTS
    #define SX_MAX_HINTS        16
#endif
#if !defined SX_HINT_INTERVAL
    #define SX_HINT_INTERVAL    500
#endif
#if !defined SX_HINT_FULL_EVERY
    #define SX_HINT_FULL_EVERY  6
#endif

const SX_RPC_SERVER_COMMAND = 50;

enum E_SX_FILE {
    sxFileName[64],
    sxFileVersion[24],
    sxFileSize
}

enum E_SX_MODEL {
    sxModelKind,
    sxModelCarrier,
    sxModelDff[64],
    sxModelTxd[64],
    sxModelCol[64],
    Float:sxModelDrawDist,
    bool:sxModelOptional,
    bool:sxModelNativeDL
}

enum E_SX_VARIANT {
    sxVariantName[32],
    sxVariantBase,
    sxVariantDff[64],
    sxVariantTxd[64]
}

enum E_SX_WEAPON_SKIN {
    sxWeaponSkinName[32],
    sxWeaponSkinModel,
    sxWeaponSkinDff[64],
    sxWeaponSkinTxd[64]
}

enum E_SX_TRACK {
    sxTrackHandle,
    sxTrackType,
    sxTrackTarget,
    sxTrackExpire
}

enum E_SX_SOUND {
    sxSoundKind,
    sxSoundId,
    sxSoundLine[160]
}

static
    gSX_AssetURL[128],
    gSX_DefaultTimecyc[64],
    gSX_Files[SX_MAX_FILES][E_SX_FILE],
    gSX_FileCount,
    gSX_Models[SX_MAX_MODELS][E_SX_MODEL],
    gSX_ModelCount,
    gSX_Sounds[SX_MAX_SOUNDS][E_SX_SOUND],
    gSX_Variants[SX_MAX_VARIANTS][E_SX_VARIANT],
    gSX_VariantCount,
    gSX_VehicleVariant[MAX_VEHICLES],
    gSX_ModelDriveSide[212],
    gSX_VariantDriveNames[SX_MAX_VARIANTS][32],
    gSX_VariantDriveSides[SX_MAX_VARIANTS],
    gSX_VariantDriveCount,
    gSX_WeaponSkins[SX_MAX_WEAPON_SKINS][E_SX_WEAPON_SKIN],
    gSX_WeaponSkinCount,
    bool:gSX_PlayerWeaponSkin[MAX_PLAYERS][SX_MAX_WEAPON_SKINS],
    gSX_SoundCount,
    gSX_Ifp[SX_MAX_IFP][64],
    gSX_IfpCount,
    bool:gSX_Active[MAX_PLAYERS],
    gSX_Client[MAX_PLAYERS],
    gSX_Track[MAX_PLAYERS][SX_MAX_TRACK][E_SX_TRACK],
    Float:gSX_HintVeh[MAX_VEHICLES][4],
    Float:gSX_HintPed[MAX_PLAYERS][3],
    bool:gSX_HintVehMoved[MAX_VEHICLES],
    bool:gSX_HintPedMoved[MAX_PLAYERS],
    gSX_HintCycle,
    gSX_HintTimer;

forward SX_HintTick();
stock SX_Send(playerid, const line[])
{
    if (!gSX_Active[playerid]) return 0;
    new len = strlen(line), pos, part[SX_CHUNK + 1], buf[144], n;
    do {
        n = len - pos;
        if (n > SX_CHUNK) n = SX_CHUNK;
        strmid(part, line, pos, pos + n, sizeof part);
        pos += n;
        format(buf, sizeof buf, "#SX:%c%s", (pos >= len) ? '.' : '>', part);
        SendClientMessage(playerid, -1, buf);
    } while (pos < len);
    return 1;
}

stock SX_SendAll(const line[])
{
    for (new i = 0; i < MAX_PLAYERS; i++) {
        if (gSX_Active[i]) SX_Send(i, line);
    }
}

static stock SX_TrackAdd(playerid, handle, type, target, duration)
{
    if (gSX_Client[playerid] != SX_CLIENT_ANDROID || type == SX_ATTACH_WORLD) return;
    new now = GetTickCount(), slot = -1, oldest = 0;
    for (new i = 0; i < SX_MAX_TRACK; i++) {
        if (gSX_Track[playerid][i][sxTrackType] == SX_ATTACH_WORLD || gSX_Track[playerid][i][sxTrackHandle] == handle) {
            slot = i;
            break;
        }
        if (gSX_Track[playerid][i][sxTrackExpire] && gSX_Track[playerid][i][sxTrackExpire] - now < gSX_Track[playerid][oldest][sxTrackExpire] - now) oldest = i;
    }
    if (slot == -1) slot = oldest;
    gSX_Track[playerid][slot][sxTrackHandle] = handle;
    gSX_Track[playerid][slot][sxTrackType] = type;
    gSX_Track[playerid][slot][sxTrackTarget] = target;
    gSX_Track[playerid][slot][sxTrackExpire] = (duration > 0) ? (now + duration) : 0;
}

static stock SX_TrackRemove(playerid, handle)
{
    for (new i = 0; i < SX_MAX_TRACK; i++) {
        if (gSX_Track[playerid][i][sxTrackHandle] == handle) gSX_Track[playerid][i][sxTrackType] = SX_ATTACH_WORLD;
    }
}

static stock SX_TrackClear(playerid)
{
    for (new i = 0; i < SX_MAX_TRACK; i++) gSX_Track[playerid][i][sxTrackType] = SX_ATTACH_WORLD;
}

static stock bool:SX_IsTracked(playerid, type, target)
{
    new now = GetTickCount();
    for (new i = 0; i < SX_MAX_TRACK; i++) {
        if (gSX_Track[playerid][i][sxTrackType] != type || gSX_Track[playerid][i][sxTrackTarget] != target) continue;
        if (gSX_Track[playerid][i][sxTrackExpire] && now - gSX_Track[playerid][i][sxTrackExpire] > 0) {
            gSX_Track[playerid][i][sxTrackType] = SX_ATTACH_WORLD;
            continue;
        }
        return true;
    }
    return false;
}

static stock bool:SX_PlayerHasSkins(playerid)
{
    for (new i = 0; i < gSX_WeaponSkinCount; i++) {
        if (gSX_PlayerWeaponSkin[playerid][i]) return true;
    }
    return false;
}

static stock bool:SX_HasEngineSound(modelid)
{
    for (new i = 0; i < gSX_SoundCount; i++) {
        if (gSX_Sounds[i][sxSoundKind] == 2 && gSX_Sounds[i][sxSoundId] == modelid) return true;
    }
    return false;
}

static stock bool:SX_WantsPedHint(playerid, p)
{
    if (!IsPlayerConnected(p)) return false;
    if (!SX_PlayerHasSkins(p) && !SX_IsTracked(playerid, SX_ATTACH_PLAYER, p)) return false;
    return p == playerid || IsPlayerStreamedIn(p, playerid);
}

static stock bool:SX_WantsVehHint(playerid, v)
{
    new model = GetVehicleModel(v);
    if (!model) return false;
    if (!gSX_VehicleVariant[v] && !SX_HasEngineSound(model) && !SX_IsTracked(playerid, SX_ATTACH_VEHICLE, v)) return false;
    return bool:IsVehicleStreamedIn(v, playerid);
}

static stock SX_PedEntry(p, entry[], size = sizeof entry)
{
    new Float:x, Float:y, Float:z;
    GetPlayerPos(p, x, y, z);
    format(entry, size, "|p,%d,%d,%.0f,%.0f,%.0f", p, GetPlayerVehicleID(p), x, y, z);
}

static stock SX_VehEntry(v, entry[], size = sizeof entry)
{
    new Float:x, Float:y, Float:z, engine, lights, alarm, doors, bonnet, boot, objective;
    GetVehiclePos(v, x, y, z);
    GetVehicleParamsEx(v, engine, lights, alarm, doors, bonnet, boot, objective);
    format(entry, size, "|v,%d,%d,%.0f,%.0f,%.0f,%d", v, GetVehicleModel(v), x, y, z, engine != 0);
}

static stock SX_SendHints(playerid, bool:full)
{
    new line[SX_LINE], entry[48], count = 0, Float:x, Float:y, Float:z;
    line = "ent";
    for (new p = 0; p < MAX_PLAYERS; p++) {
        if (!full && !gSX_HintPedMoved[p]) continue;
        if (!SX_WantsPedHint(playerid, p)) continue;
        SX_PedEntry(p, entry);
        strcat(line, entry);
        if (++count >= SX_MAX_HINTS) {
            SX_Send(playerid, line);
            line = "ent";
            count = 0;
        }
    }
    for (new v = 1; v < MAX_VEHICLES; v++) {
        if (!full && !gSX_HintVehMoved[v]) continue;
        if (!SX_WantsVehHint(playerid, v)) continue;
        SX_VehEntry(v, entry);
        strcat(line, entry);
        if (++count >= SX_MAX_HINTS) {
            SX_Send(playerid, line);
            line = "ent";
            count = 0;
        }
    }
    for (new i = 0; i < SX_MAX_TRACK && count < SX_MAX_HINTS; i++) {
        if (gSX_Track[playerid][i][sxTrackType] != SX_ATTACH_OBJECT) continue;
        new o = gSX_Track[playerid][i][sxTrackTarget];
        if (!IsValidObject(o)) continue;
        GetObjectPos(o, x, y, z);
        format(entry, sizeof entry, "|o,%d,0,%.2f,%.2f,%.2f", o, x, y, z);
        strcat(line, entry);
        count++;
    }
    if (count) SX_Send(playerid, line);
}

static stock SX_UpdateMoved()
{
    new Float:x, Float:y, Float:z, engine, lights, alarm, doors, bonnet, boot, objective;
    for (new v = 1; v < MAX_VEHICLES; v++) {
        gSX_HintVehMoved[v] = false;
        if (!GetVehicleModel(v)) continue;
        GetVehiclePos(v, x, y, z);
        GetVehicleParamsEx(v, engine, lights, alarm, doors, bonnet, boot, objective);
        if (VectorSize(x - gSX_HintVeh[v][0], y - gSX_HintVeh[v][1], z - gSX_HintVeh[v][2]) > 3.0 || floatround(gSX_HintVeh[v][3]) != ((engine != 0) ? 1 : 0)) {
            gSX_HintVeh[v][0] = x;
            gSX_HintVeh[v][1] = y;
            gSX_HintVeh[v][2] = z;
            gSX_HintVeh[v][3] = (engine != 0) ? 1.0 : 0.0;
            gSX_HintVehMoved[v] = true;
        }
    }
    for (new p = 0; p < MAX_PLAYERS; p++) {
        gSX_HintPedMoved[p] = false;
        if (!IsPlayerConnected(p)) continue;
        GetPlayerPos(p, x, y, z);
        if (VectorSize(x - gSX_HintPed[p][0], y - gSX_HintPed[p][1], z - gSX_HintPed[p][2]) > 3.0) {
            gSX_HintPed[p][0] = x;
            gSX_HintPed[p][1] = y;
            gSX_HintPed[p][2] = z;
            gSX_HintPedMoved[p] = true;
        }
    }
}

public SX_HintTick()
{
    new bool:any = false;
    for (new i = 0; i < MAX_PLAYERS; i++) {
        if (gSX_Active[i] && gSX_Client[i] == SX_CLIENT_ANDROID) {
            any = true;
            break;
        }
    }
    if (!any) return 1;
    SX_UpdateMoved();
    new bool:full = (++gSX_HintCycle % SX_HINT_FULL_EVERY) == 0;
    for (new i = 0; i < MAX_PLAYERS; i++) {
        if (gSX_Active[i] && gSX_Client[i] == SX_CLIENT_ANDROID) SX_SendHints(i, full);
    }
    return 1;
}

static stock SX_HintOne(forplayerid, type, id)
{
    if (!(0 <= forplayerid < MAX_PLAYERS) || !gSX_Active[forplayerid] || gSX_Client[forplayerid] != SX_CLIENT_ANDROID) return;
    new line[64] = "ent";
    if (type == SX_ATTACH_VEHICLE) {
        if (!SX_WantsVehHint(forplayerid, id)) return;
        SX_VehEntry(id, line[3], sizeof line - 3);
    } else {
        if (!SX_WantsPedHint(forplayerid, id)) return;
        SX_PedEntry(id, line[3], sizeof line - 3);
    }
    SX_Send(forplayerid, line);
}

stock bool:SX_IsActive(playerid)
{
    return (0 <= playerid < MAX_PLAYERS) && gSX_Active[playerid];
}

stock SX_GetClient(playerid)
{
    return (0 <= playerid < MAX_PLAYERS) ? gSX_Client[playerid] : SX_CLIENT_NONE;
}

stock SX_SetAssetURL(const url[])
{
    format(gSX_AssetURL, sizeof gSX_AssetURL, "%s", url);
}

stock SX_AddFile(const name[], const version[] = "1", size = 0)
{
    for (new i = 0; i < gSX_FileCount; i++) {
        if (!strcmp(gSX_Files[i][sxFileName], name, true)) {
            format(gSX_Files[i][sxFileVersion], 24, "%s", version);
            gSX_Files[i][sxFileSize] = size;
            return i;
        }
    }
    if (gSX_FileCount >= SX_MAX_FILES) return -1;
    new i = gSX_FileCount++;
    format(gSX_Files[i][sxFileName], 64, "%s", name);
    format(gSX_Files[i][sxFileVersion], 24, "%s", version);
    gSX_Files[i][sxFileSize] = size;
    return i;
}

static stock SX_AddModelEntry(kind, carrier, const dff[], const txd[], bool:nativeDL, const col[] = "", Float:drawdist = 0.0)
{
    if (gSX_ModelCount >= SX_MAX_MODELS) return -1;
    new i = gSX_ModelCount++;
    gSX_Models[i][sxModelKind] = kind;
    gSX_Models[i][sxModelCarrier] = carrier;
    format(gSX_Models[i][sxModelDff], 64, "%s", dff);
    format(gSX_Models[i][sxModelTxd], 64, "%s", txd);
    format(gSX_Models[i][sxModelCol], 64, "%s", col);
    gSX_Models[i][sxModelDrawDist] = drawdist;
    gSX_Models[i][sxModelOptional] = false;
    gSX_Models[i][sxModelNativeDL] = nativeDL;
    SX_AddFile(dff);
    SX_AddFile(txd);
    if (col[0]) SX_AddFile(col);
    return i;
}

stock SX_AddCharModel(baseid, newid, const dff[], const txd[])
{
    AddCharModel(baseid, newid, dff, txd);
    return SX_AddModelEntry(SX_MODEL_PED, baseid, dff, txd, true);
}

stock SX_AddSimpleModel(virtualworld, baseid, newid, const dff[], const txd[])
{
    AddSimpleModel(virtualworld, baseid, newid, dff, txd);
    return SX_AddModelEntry(SX_MODEL_OBJECT, baseid, dff, txd, true);
}

stock SX_AddCarrierSkin(carrierid, const dff[], const txd[])
{
    return SX_AddModelEntry(SX_MODEL_PED, carrierid, dff, txd, false);
}

stock SX_AddCarrierObject(carrierid, const dff[], const txd[], const col[] = "", Float:drawdist = 0.0)
{
    return SX_AddModelEntry(SX_MODEL_OBJECT, carrierid, dff, txd, false, col, drawdist);
}

stock SX_AddWeaponModel(weaponmodelid, const dff[], const txd[])
{
    return SX_AddModelEntry(SX_MODEL_WEAPON, weaponmodelid, dff, txd, false);
}

stock SX_AddOptionalModel(kind, carrierid, const dff[], const txd[], const col[] = "", Float:drawdist = 0.0)
{
    new i = SX_AddModelEntry(kind, carrierid, dff, txd, false, col, drawdist);
    if (i != -1) gSX_Models[i][sxModelOptional] = true;
    return i;
}

static stock SX_ModelLine(index, line[], size = sizeof line)
{
    static const kinds[][] = {"ped", "veh", "obj", "wep"};
    format(line, size, "model|%s|%d|%s|%s|%s|%.1f", kinds[gSX_Models[index][sxModelKind]], gSX_Models[index][sxModelCarrier], gSX_Models[index][sxModelDff], gSX_Models[index][sxModelTxd], gSX_Models[index][sxModelCol], gSX_Models[index][sxModelDrawDist]);
}

stock SX_EnableModel(playerid, index)
{
    if (index < 0 || index >= gSX_ModelCount) return 0;
    new line[256];
    SX_ModelLine(index, line);
    return SX_Send(playerid, line);
}

stock SX_DisableModel(playerid, index)
{
    if (index < 0 || index >= gSX_ModelCount) return 0;
    new line[32];
    format(line, sizeof line, "unmodel|%d", gSX_Models[index][sxModelCarrier]);
    return SX_Send(playerid, line);
}

stock SX_AddCustomMapping(carrierid, const name[], const txd[], Float:x, Float:y, Float:z, Float:rz = 0.0, Float:drawdist = 300.0)
{
    new dff[64], col[64];
    format(dff, sizeof dff, "%s.dff", name);
    format(col, sizeof col, "%s.col", name);
    SX_AddCarrierObject(carrierid, dff, txd, col, drawdist);
    return CreateObject(carrierid, x, y, z, 0.0, 0.0, rz, drawdist);
}

stock SX_AddVehicleModel(carrierid, const dff[], const txd[])
{
    return SX_AddModelEntry(SX_MODEL_VEHICLE, carrierid, dff, txd, false);
}

static stock SX_AddSoundEntry(kind, id, const line[])
{
    for (new i = 0; i < gSX_SoundCount; i++) {
        if (gSX_Sounds[i][sxSoundKind] == kind && gSX_Sounds[i][sxSoundId] == id) {
            format(gSX_Sounds[i][sxSoundLine], 160, "%s", line);
            SX_SendAll(line);
            return i;
        }
    }
    if (gSX_SoundCount >= SX_MAX_SOUNDS) return -1;
    new i = gSX_SoundCount++;
    gSX_Sounds[i][sxSoundKind] = kind;
    gSX_Sounds[i][sxSoundId] = id;
    format(gSX_Sounds[i][sxSoundLine], 160, "%s", line);
    SX_SendAll(line);
    return i;
}

stock SX_RegisterWeaponSound(weaponid, const file[], Float:range = 60.0, Float:volume = 1.0)
{
    new line[160];
    if (file[0]) SX_AddFile(file);
    format(line, sizeof line, "wsnd|%d|%s|%.1f|%.2f", weaponid, file, range, volume);
    return SX_AddSoundEntry(0, weaponid, line);
}

stock SX_RegisterWeaponSwap(weaponid, asweaponid)
{
    new line[64];
    format(line, sizeof line, "wswap|%d|%d", weaponid, asweaponid);
    return SX_AddSoundEntry(1, weaponid, line);
}

stock SX_RegisterEngineSound(modelid, const file[], Float:range = 50.0, Float:volume = 1.0, Float:minpitch = 0.6, Float:maxpitch = 1.8, bool:muteoriginal = true)
{
    new line[160];
    if (file[0]) SX_AddFile(file);
    format(line, sizeof line, "vsnd|%d|%s|%.1f|%.2f|%.2f|%.2f|%d", modelid, file, range, volume, minpitch, maxpitch, _:muteoriginal);
    return SX_AddSoundEntry(2, modelid, line);
}

stock SX_RegisterVehicleSwap(modelid, asmodelid)
{
    new line[64];
    format(line, sizeof line, "vswap|%d|%d", modelid, asmodelid);
    return SX_AddSoundEntry(3, modelid, line);
}

stock SX_AddVehicleVariant(const name[], basemodelid, const dff[], const txd[])
{
    new i = -1;
    for (new v = 0; v < gSX_VariantCount; v++) {
        if (!strcmp(gSX_Variants[v][sxVariantName], name, true)) {
            i = v;
            break;
        }
    }
    if (i == -1) {
        if (gSX_VariantCount >= SX_MAX_VARIANTS) return -1;
        i = gSX_VariantCount++;
    }
    format(gSX_Variants[i][sxVariantName], 32, "%s", name);
    gSX_Variants[i][sxVariantBase] = basemodelid;
    format(gSX_Variants[i][sxVariantDff], 64, "%s", dff);
    format(gSX_Variants[i][sxVariantTxd], 64, "%s", txd);
    SX_AddFile(dff);
    SX_AddFile(txd);
    new line[192];
    format(line, sizeof line, "vvar|%s|%d|%s|%s", name, basemodelid, dff, txd);
    SX_SendAll(line);
    return i;
}

stock SX_SetVehicleVariant(vehicleid, const name[])
{
    if (vehicleid < 0 || vehicleid >= MAX_VEHICLES) return 0;
    new index = 0;
    if (name[0]) {
        for (new v = 0; v < gSX_VariantCount; v++) {
            if (!strcmp(gSX_Variants[v][sxVariantName], name, true)) {
                index = v + 1;
                break;
            }
        }
        if (!index) return 0;
    }
    gSX_VehicleVariant[vehicleid] = index;
    new line[64];
    if (index) format(line, sizeof line, "vset|%d|%s", vehicleid, gSX_Variants[index - 1][sxVariantName]);
    else format(line, sizeof line, "vset|%d|", vehicleid);
    SX_SendAll(line);
    return 1;
}

stock SX_ResetVehicleVariant(vehicleid)
{
    return SX_SetVehicleVariant(vehicleid, "");
}

stock SX_CreateVehicleVariant(const name[], modelid, Float:x, Float:y, Float:z, Float:angle, color1, color2, respawn_delay, addsiren = 0)
{
    new vehicleid = CreateVehicle(modelid, x, y, z, angle, color1, color2, respawn_delay, addsiren);
    if (vehicleid != INVALID_VEHICLE_ID) SX_SetVehicleVariant(vehicleid, name);
    return vehicleid;
}

stock SX_AddCustomVehicle(customid, basemodelid, const dff[], const txd[])
{
    new name[16];
    format(name, sizeof name, "cv%d", customid);
    return SX_AddVehicleVariant(name, basemodelid, dff, txd);
}

stock SX_CreateCustomVehicle(customid, Float:x, Float:y, Float:z, Float:angle, color1, color2, respawn_delay, addsiren = 0)
{
    new name[16];
    format(name, sizeof name, "cv%d", customid);
    for (new v = 0; v < gSX_VariantCount; v++) {
        if (!strcmp(gSX_Variants[v][sxVariantName], name, true)) return SX_CreateVehicleVariant(name, gSX_Variants[v][sxVariantBase], x, y, z, angle, color1, color2, respawn_delay, addsiren);
    }
    return INVALID_VEHICLE_ID;
}

stock SX_SetVehicleCustomModel(vehicleid, customid)
{
    new name[16];
    if (customid > 0) format(name, sizeof name, "cv%d", customid);
    return SX_SetVehicleVariant(vehicleid, name);
}

stock SX_GetVehicleCustomModel(vehicleid)
{
    if (vehicleid < 0 || vehicleid >= MAX_VEHICLES || !gSX_VehicleVariant[vehicleid]) return 0;
    new const name[] = "cv";
    if (strcmp(gSX_Variants[gSX_VehicleVariant[vehicleid] - 1][sxVariantName], name, true, 2) != 0) return 0;
    return strval(gSX_Variants[gSX_VehicleVariant[vehicleid] - 1][sxVariantName][2]);
}

stock SX_GetVehicleModelEx(vehicleid)
{
    new custom = SX_GetVehicleCustomModel(vehicleid);
    return custom ? custom : GetVehicleModel(vehicleid);
}

stock SX_FindWeaponSkin(const name[])
{
    for (new i = 0; i < gSX_WeaponSkinCount; i++) {
        if (!strcmp(gSX_WeaponSkins[i][sxWeaponSkinName], name, true)) return i;
    }
    return -1;
}

stock SX_AddWeaponSkin(const name[], weaponmodelid, const dff[], const txd[])
{
    new i = SX_FindWeaponSkin(name);
    if (i == -1) {
        if (gSX_WeaponSkinCount >= SX_MAX_WEAPON_SKINS) return -1;
        i = gSX_WeaponSkinCount++;
    }
    format(gSX_WeaponSkins[i][sxWeaponSkinName], 32, "%s", name);
    gSX_WeaponSkins[i][sxWeaponSkinModel] = weaponmodelid;
    format(gSX_WeaponSkins[i][sxWeaponSkinDff], 64, "%s", dff);
    format(gSX_WeaponSkins[i][sxWeaponSkinTxd], 64, "%s", txd);
    SX_AddFile(dff);
    SX_AddFile(txd);
    new line[192];
    format(line, sizeof line, "wvar|%s|%d|%s|%s", name, weaponmodelid, dff, txd);
    SX_SendAll(line);
    return i;
}

stock SX_SetPlayerWeaponSkin(playerid, const name[])
{
    if (playerid < 0 || playerid >= MAX_PLAYERS) return 0;
    new index = SX_FindWeaponSkin(name);
    if (index == -1) return 0;
    new model = gSX_WeaponSkins[index][sxWeaponSkinModel];
    for (new i = 0; i < gSX_WeaponSkinCount; i++) {
        if (gSX_WeaponSkins[i][sxWeaponSkinModel] == model) gSX_PlayerWeaponSkin[playerid][i] = false;
    }
    gSX_PlayerWeaponSkin[playerid][index] = true;
    new line[64];
    format(line, sizeof line, "wset|%d|%d|%s", playerid, model, gSX_WeaponSkins[index][sxWeaponSkinName]);
    SX_SendAll(line);
    return 1;
}

stock SX_ResetPlayerWeaponSkin(playerid, weaponmodelid)
{
    if (playerid < 0 || playerid >= MAX_PLAYERS) return 0;
    for (new i = 0; i < gSX_WeaponSkinCount; i++) {
        if (gSX_WeaponSkins[i][sxWeaponSkinModel] == weaponmodelid) gSX_PlayerWeaponSkin[playerid][i] = false;
    }
    new line[48];
    format(line, sizeof line, "wset|%d|%d|", playerid, weaponmodelid);
    SX_SendAll(line);
    return 1;
}

stock bool:SX_HasPlayerWeaponSkin(playerid, const name[])
{
    new index = SX_FindWeaponSkin(name);
    return index != -1 && gSX_PlayerWeaponSkin[playerid][index];
}

static stock SX_ClearPlayerWeaponSkins(playerid)
{
    new bool:had = false;
    for (new i = 0; i < gSX_WeaponSkinCount; i++) {
        if (gSX_PlayerWeaponSkin[playerid][i]) had = true;
        gSX_PlayerWeaponSkin[playerid][i] = false;
    }
    if (!had) return;
    new line[32];
    format(line, sizeof line, "wset|%d|-1|", playerid);
    SX_SendAll(line);
}

stock SX_RegisterVehicleHandling(modelid, asmodelid)
{
    new line[32];
    format(line, sizeof line, "vhand|%d|%d", modelid, asmodelid);
    return SX_AddSoundEntry(5, modelid, line);
}

stock SX_SetVehicleDriveSide(modelid, side)
{
    if (modelid < 400 || modelid > 611 || side < SX_DRIVE_AUTO || side > SX_DRIVE_RHD) return 0;
    gSX_ModelDriveSide[modelid - 400] = side;
    new line[32];
    format(line, sizeof line, "vdrive|m|%d|%d", modelid, side);
    SX_SendAll(line);
    return 1;
}

stock SX_SetVehicleVariantDriveSide(const name[], side)
{
    if (!name[0] || side < SX_DRIVE_AUTO || side > SX_DRIVE_RHD) return 0;
    new idx = -1;
    for (new i = 0; i < gSX_VariantDriveCount; i++) {
        if (!strcmp(gSX_VariantDriveNames[i], name, true)) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        if (side == SX_DRIVE_AUTO) {
            new line[64];
            format(line, sizeof line, "vdrive|v|%s|%d", name, side);
            SX_SendAll(line);
            return 1;
        }
        if (gSX_VariantDriveCount >= SX_MAX_VARIANTS) return 0;
        idx = gSX_VariantDriveCount++;
        format(gSX_VariantDriveNames[idx], 32, "%s", name);
    }
    gSX_VariantDriveSides[idx] = side;
    new line[64];
    format(line, sizeof line, "vdrive|v|%s|%d", gSX_VariantDriveNames[idx], side);
    SX_SendAll(line);
    return 1;
}

stock SX_SetCustomVehicleDriveSide(customid, side)
{
    if (customid <= 0) return 0;
    new name[32];
    format(name, sizeof name, "cv%d", customid);
    return SX_SetVehicleVariantDriveSide(name, side);
}

stock SX_RegisterObjectAnim(modelid, const ifp[], const anim[], bool:loop = true)
{
    new line[160];
    SX_RegisterIFP(ifp);
    format(line, sizeof line, "objanim|%d|%s|%s|%d", modelid, ifp, anim, _:loop);
    return SX_AddSoundEntry(4, modelid, line);
}

stock SX_RegisterIFP(const file[])
{
    for (new i = 0; i < gSX_IfpCount; i++) {
        if (!strcmp(gSX_Ifp[i], file, true)) return i;
    }
    if (gSX_IfpCount >= SX_MAX_IFP) return -1;
    SX_AddFile(file);
    new i = gSX_IfpCount++;
    format(gSX_Ifp[i], 64, "%s", file);
    return i;
}

stock SX_SetDefaultTimecyc(const file[])
{
    format(gSX_DefaultTimecyc, sizeof gSX_DefaultTimecyc, "%s", file);
    if (file[0]) SX_AddFile(file);
}

stock SX_SetTimecyc(playerid, const file[])
{
    new line[96];
    format(line, sizeof line, "tcyc|%s", file);
    return SX_Send(playerid, line);
}

stock SX_PlaySound(playerid, handle, const file[], Float:x = 0.0, Float:y = 0.0, Float:z = 0.0, Float:range = 0.0, Float:volume = 1.0, bool:loop = false)
{
    new line[192];
    format(line, sizeof line, "sfx|%d|%s|w|-1|%.3f|%.3f|%.3f|%.1f|%.2f|%d", handle, file, x, y, z, range, volume, _:loop);
    return SX_Send(playerid, line);
}

stock SX_PlaySoundAttached(playerid, handle, const file[], attachtype, targetid, Float:range = 30.0, Float:volume = 1.0, bool:loop = false, Float:ox = 0.0, Float:oy = 0.0, Float:oz = 0.0)
{
    static const types[][] = {"w", "p", "v", "o"};
    new line[192];
    format(line, sizeof line, "sfx|%d|%s|%s|%d|%.3f|%.3f|%.3f|%.1f|%.2f|%d", handle, file, types[attachtype & 3], targetid, ox, oy, oz, range, volume, _:loop);
    if (!SX_Send(playerid, line)) return 0;
    SX_TrackAdd(playerid, handle, attachtype & 3, targetid, loop ? 0 : 30000);
    return 1;
}

stock SX_StopSound(playerid, handle)
{
    new line[32];
    format(line, sizeof line, "sfxstop|%d", handle);
    SX_TrackRemove(playerid, handle);
    return SX_Send(playerid, line);
}

stock SX_CreateEffect(playerid, handle, const name[], Float:x, Float:y, Float:z, duration = 0)
{
    new line[160];
    format(line, sizeof line, "fx|%d|%s|w|-1|%.3f|%.3f|%.3f|%d", handle, name, x, y, z, duration);
    return SX_Send(playerid, line);
}

stock SX_AttachEffect(playerid, handle, const name[], attachtype, targetid, Float:ox = 0.0, Float:oy = 0.0, Float:oz = 0.0, duration = -1)
{
    static const types[][] = {"w", "p", "v", "o"};
    new line[160];
    format(line, sizeof line, "fx|%d|%s|%s|%d|%.3f|%.3f|%.3f|%d", handle, name, types[attachtype & 3], targetid, ox, oy, oz, duration);
    if (!SX_Send(playerid, line)) return 0;
    SX_TrackAdd(playerid, handle, attachtype & 3, targetid, duration < 0 ? 0 : (duration == 0 ? 5000 : duration));
    return 1;
}

stock SX_StopEffect(playerid, handle)
{
    new line[32];
    format(line, sizeof line, "fxstop|%d", handle);
    SX_TrackRemove(playerid, handle);
    return SX_Send(playerid, line);
}

stock SX_SetPostFX(playerid, const name[], enable)
{
    new line[64];
    format(line, sizeof line, "postfx|%s|%d", name, enable);
    return SX_Send(playerid, line);
}

stock SX_ShakeCamera(playerid, Float:force)
{
    new line[32];
    format(line, sizeof line, "shake|%.3f", force);
    return SX_Send(playerid, line);
}

stock SX_PlayAnim(forplayerid, targetid, const ifp[], const anim[], bool:loop = false, bool:partial = false, Float:delta = 4.0)
{
    new line[160];
    format(line, sizeof line, "anim|%d|%s|%s|%d|%d|%.2f", targetid, ifp, anim, _:loop, _:partial, delta);
    return SX_Send(forplayerid, line);
}

stock SX_PlayAnimForAll(targetid, const ifp[], const anim[], bool:loop = false, bool:partial = false, Float:delta = 4.0)
{
    new line[160];
    format(line, sizeof line, "anim|%d|%s|%s|%d|%d|%.2f", targetid, ifp, anim, _:loop, _:partial, delta);
    SX_SendAll(line);
}

stock SX_StopAnimForAll(targetid)
{
    new line[32];
    format(line, sizeof line, "animstop|%d", targetid);
    SX_SendAll(line);
}

stock SX_UICreate(playerid, id, parent, const type[], const props[] = "")
{
    new line[SX_LINE];
    if (props[0]) format(line, sizeof line, "ui+|%d|%d|%s|%s", id, parent, type, props);
    else format(line, sizeof line, "ui+|%d|%d|%s", id, parent, type);
    return SX_Send(playerid, line);
}

stock SX_UISet(playerid, id, const props[])
{
    new line[SX_LINE];
    format(line, sizeof line, "ui=|%d|%s", id, props);
    return SX_Send(playerid, line);
}

stock SX_UIDestroy(playerid, id)
{
    new line[32];
    format(line, sizeof line, "ui-|%d", id);
    return SX_Send(playerid, line);
}

stock SX_UIFade(playerid, id, Float:alpha, ms)
{
    new line[48];
    format(line, sizeof line, "uifade|%d|%.2f|%d", id, alpha, ms);
    return SX_Send(playerid, line);
}

stock SX_UIClear(playerid)
{
    return SX_Send(playerid, "uiclear");
}

stock SX_UICursor(playerid, bool:toggle)
{
    return SX_Send(playerid, toggle ? ("uicursor|1") : ("uicursor|0"));
}

static stock SX_SyncPlayer(playerid)
{
    new line[256];
    for (new i = 0; i < gSX_FileCount; i++) {
        format(line, sizeof line, "file|%s|%s|%d", gSX_Files[i][sxFileName], gSX_Files[i][sxFileVersion], gSX_Files[i][sxFileSize]);
        SX_Send(playerid, line);
    }
    for (new i = 0; i < gSX_ModelCount; i++) {
        if (gSX_Models[i][sxModelOptional]) continue;
        if (gSX_Models[i][sxModelNativeDL] && gSX_Client[playerid] == SX_CLIENT_03DL) continue;
        SX_ModelLine(i, line);
        SX_Send(playerid, line);
    }
    for (new i = 0; i < gSX_IfpCount; i++) {
        format(line, sizeof line, "ifp|%s", gSX_Ifp[i]);
        SX_Send(playerid, line);
    }
    for (new i = 0; i < gSX_SoundCount; i++) {
        SX_Send(playerid, gSX_Sounds[i][sxSoundLine]);
    }
    for (new i = 0; i < gSX_VariantCount; i++) {
        format(line, sizeof line, "vvar|%s|%d|%s|%s", gSX_Variants[i][sxVariantName], gSX_Variants[i][sxVariantBase], gSX_Variants[i][sxVariantDff], gSX_Variants[i][sxVariantTxd]);
        SX_Send(playerid, line);
    }
    for (new v = 0; v < MAX_VEHICLES; v++) {
        if (!gSX_VehicleVariant[v]) continue;
        format(line, sizeof line, "vset|%d|%s", v, gSX_Variants[gSX_VehicleVariant[v] - 1][sxVariantName]);
        SX_Send(playerid, line);
    }
    for (new m = 0; m < sizeof gSX_ModelDriveSide; m++) {
        if (!gSX_ModelDriveSide[m]) continue;
        format(line, sizeof line, "vdrive|m|%d|%d", m + 400, gSX_ModelDriveSide[m]);
        SX_Send(playerid, line);
    }
    for (new i = 0; i < gSX_VariantDriveCount; i++) {
        if (!gSX_VariantDriveSides[i]) continue;
        format(line, sizeof line, "vdrive|v|%s|%d", gSX_VariantDriveNames[i], gSX_VariantDriveSides[i]);
        SX_Send(playerid, line);
    }
    for (new i = 0; i < gSX_WeaponSkinCount; i++) {
        format(line, sizeof line, "wvar|%s|%d|%s|%s", gSX_WeaponSkins[i][sxWeaponSkinName], gSX_WeaponSkins[i][sxWeaponSkinModel], gSX_WeaponSkins[i][sxWeaponSkinDff], gSX_WeaponSkins[i][sxWeaponSkinTxd]);
        SX_Send(playerid, line);
    }
    for (new p = 0; p < MAX_PLAYERS; p++) {
        for (new i = 0; i < gSX_WeaponSkinCount; i++) {
            if (!gSX_PlayerWeaponSkin[p][i]) continue;
            format(line, sizeof line, "wset|%d|%d|%s", p, gSX_WeaponSkins[i][sxWeaponSkinModel], gSX_WeaponSkins[i][sxWeaponSkinName]);
            SX_Send(playerid, line);
        }
    }
    if (gSX_DefaultTimecyc[0]) SX_SetTimecyc(playerid, gSX_DefaultTimecyc);
}

static stock SX_NextField(const src[], &pos, dest[], size = sizeof dest)
{
    new i = 0;
    while (src[pos] != '\0' && src[pos] != '|') {
        if (i < size - 1) dest[i++] = src[pos];
        pos++;
    }
    dest[i] = '\0';
    if (src[pos] == '|') pos++;
    return i;
}

static stock SX_HandleClient(playerid, const text[])
{
    new pos = 0, cmd[16], field[64];
    SX_NextField(text, pos, cmd);

    if (!strcmp(cmd, "hello")) {
        SX_NextField(text, pos, field);
        SX_NextField(text, pos, field);
        if (!strcmp(field, "037R1")) gSX_Client[playerid] = SX_CLIENT_037R1;
        else if (!strcmp(field, "03DL")) gSX_Client[playerid] = SX_CLIENT_03DL;
        else if (!strcmp(field, "android")) gSX_Client[playerid] = SX_CLIENT_ANDROID;
        else return 0;
        if (gSX_Active[playerid]) return 1;
        gSX_Active[playerid] = true;
        new line[192];
        format(line, sizeof line, "ack|%d|%s", SX_PROTOCOL, gSX_AssetURL);
        SX_Send(playerid, line);
        if (gSX_Client[playerid] == SX_CLIENT_ANDROID) {
            format(line, sizeof line, "me|%d", playerid);
            SX_Send(playerid, line);
            SX_TrackClear(playerid);
            if (!gSX_HintTimer) gSX_HintTimer = SetTimer("SX_HintTick", SX_HINT_INTERVAL, true);
        }
        SX_SyncPlayer(playerid);
        if (gSX_Client[playerid] == SX_CLIENT_ANDROID) SX_SendHints(playerid, true);
        if (funcidx("SX_OnPlayerReady") != -1) CallLocalFunction("SX_OnPlayerReady", "ii", playerid, gSX_Client[playerid]);
        return 1;
    }
    if (!gSX_Active[playerid]) return 0;

    if (!strcmp(cmd, "ui")) {
        SX_NextField(text, pos, field);
        if (!strcmp(field, "click")) {
            SX_NextField(text, pos, field);
            if (funcidx("SX_OnPlayerUIClick") != -1) CallLocalFunction("SX_OnPlayerUIClick", "ii", playerid, strval(field));
        }
        return 1;
    }
    if (!strcmp(cmd, "file")) {
        new name[64];
        SX_NextField(text, pos, name);
        SX_NextField(text, pos, field);
        if (name[0] && funcidx("SX_OnPlayerFileStatus") != -1) CallLocalFunction("SX_OnPlayerFileStatus", "isi", playerid, name, strval(field));
        return 1;
    }
    return 1;
}

stock SX_ProcessCommand(playerid, const cmdtext[])
{
    if (strcmp(cmdtext, "/sx ", false, 4) != 0) return 0;
    SX_HandleClient(playerid, cmdtext[4]);
    return 1;
}

#if !defined SX_NO_RAKNET
IRPC:SX_RPC_SERVER_COMMAND(playerid, BitStream:bs)
{
    new len;
    BS_ReadValue(bs, PR_UINT32, len);
    if (len < 4 || len > 127) {
        BS_ResetReadPointer(bs);
        return 1;
    }
    new text[128];
    BS_ReadValue(bs, PR_STRING, text, len);
    text[len] = '\0';
    if (strcmp(text, "/sx ", false, 4) != 0) {
        BS_ResetReadPointer(bs);
        return 1;
    }
    SX_HandleClient(playerid, text[4]);
    return 0;
}
#endif

public OnPlayerConnect(playerid)
{
    gSX_Active[playerid] = false;
    gSX_Client[playerid] = SX_CLIENT_NONE;
    #if defined SX_OnPlayerConnect
        return SX_OnPlayerConnect(playerid);
    #else
        return 1;
    #endif
}

#if defined _ALS_OnPlayerConnect
    #undef OnPlayerConnect
#else
    #define _ALS_OnPlayerConnect
#endif
#define OnPlayerConnect SX_OnPlayerConnect
#if defined SX_OnPlayerConnect
    forward SX_OnPlayerConnect(playerid);
#endif

public OnPlayerDisconnect(playerid, reason)
{
    SX_ClearPlayerWeaponSkins(playerid);
    SX_TrackClear(playerid);
    gSX_Active[playerid] = false;
    gSX_Client[playerid] = SX_CLIENT_NONE;
    #if defined SX_OnPlayerDisconnect
        return SX_OnPlayerDisconnect(playerid, reason);
    #else
        return 1;
    #endif
}

#if defined _ALS_OnPlayerDisconnect
    #undef OnPlayerDisconnect
#else
    #define _ALS_OnPlayerDisconnect
#endif
#define OnPlayerDisconnect SX_OnPlayerDisconnect
#if defined SX_OnPlayerDisconnect
    forward SX_OnPlayerDisconnect(playerid, reason);
#endif

public OnVehicleStreamIn(vehicleid, forplayerid)
{
    SX_HintOne(forplayerid, SX_ATTACH_VEHICLE, vehicleid);
    #if defined SX_OnVehicleStreamIn
        return SX_OnVehicleStreamIn(vehicleid, forplayerid);
    #else
        return 1;
    #endif
}

#if defined _ALS_OnVehicleStreamIn
    #undef OnVehicleStreamIn
#else
    #define _ALS_OnVehicleStreamIn
#endif
#define OnVehicleStreamIn SX_OnVehicleStreamIn
#if defined SX_OnVehicleStreamIn
    forward SX_OnVehicleStreamIn(vehicleid, forplayerid);
#endif

public OnPlayerStreamIn(playerid, forplayerid)
{
    SX_HintOne(forplayerid, SX_ATTACH_PLAYER, playerid);
    #if defined SX_OnPlayerStreamIn
        return SX_OnPlayerStreamIn(playerid, forplayerid);
    #else
        return 1;
    #endif
}

#if defined _ALS_OnPlayerStreamIn
    #undef OnPlayerStreamIn
#else
    #define _ALS_OnPlayerStreamIn
#endif
#define OnPlayerStreamIn SX_OnPlayerStreamIn
#if defined SX_OnPlayerStreamIn
    forward SX_OnPlayerStreamIn(playerid, forplayerid);
#endif

#endif
