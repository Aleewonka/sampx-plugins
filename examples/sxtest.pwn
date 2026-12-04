#define FILTERSCRIPT

#include <a_samp>
#include <nex-ac>
#include <Pawn.RakNet>
#include <sampx>

#define X11_LIGHTBLUE       0xADD8E6AA
#define WHITE               "{FFFFFF}"
#define SendCustomMessage(%0,%1,%2) SendClientMessage(%0, X11_LIGHTBLUE, %1": "WHITE""%2)

#define SX_SKIN_SEB         287
#define SX_SKIN_MARIE       289
#define SX_M4_MODEL         356
#define SX_WSKIN_M4_TWD     "m4a1_twd"
#define SX_INFERNUS         411
#define SX_BANSHEE          429
#define SX_VARIANT_HURACAN  "infernus_huracan"
#define SX_VARIANT_F40      "infernus_f40"

#define SX_MAP_CARRIER      19484
#define SX_MAP_TXD          "basecamp_chiliad.txd"
#define SX_MAP_X            -2386.0
#define SX_MAP_Y            -2200.0
#define SX_MAP_Z            32.29

#define SX_ROWS             10
#define SX_UI_ROOT          1
#define SX_UI_CLOSE         2
#define SX_UI_PAGE          7
#define SX_UI_PREV          20
#define SX_UI_NEXT          21
#define SX_UI_BACK          22
#define SX_UI_ACCENT        40
#define SX_UI_STATUS        60
#define SX_UI_ROW           100

#define SX_SND_CHIME        10
#define SX_FX_FIRST         1
#define SX_FX_SLOTS         8
#define SX_FX_BASE          1000
#define SX_SND_BASE         20000

enum {
    SX_ITEM_INFERNUS,
    SX_ITEM_HURACAN,
    SX_ITEM_F40,
    SX_ITEM_BANSHEE,
    SX_ITEM_MAP_OBJECTS,
    SX_ITEM_MAP_BASECAMP,
    SX_ITEM_MAP_RANGER,
    SX_ITEM_MAP_TRAILHEAD,
    SX_ITEM_SKIN_SEB,
    SX_ITEM_SKIN_MARIE,
    SX_ITEM_WEP_M4,
    SX_ITEM_WEP_SWAP,
    SX_ITEM_WEP_GUNSHOT,
    SX_ITEM_FX_FIRE,
    SX_ITEM_FX_FOUNTAIN,
    SX_ITEM_FX_HYDRANT,
    SX_ITEM_FX_SMOKE,
    SX_ITEM_FX_TEARGAS,
    SX_ITEM_FX_EXPLOSION,
    SX_ITEM_PFX_GRAIN,
    SX_ITEM_PFX_NIGHT,
    SX_ITEM_PFX_CCTV,
    SX_ITEM_PFX_HAZE,
    SX_ITEM_PFX_SPEED,
    SX_ITEM_PFX_RAIN,
    SX_ITEM_SHAKE_LIGHT,
    SX_ITEM_SHAKE_HEAVY,
    SX_ITEM_TCYC_CRIMSON,
    SX_ITEM_SND_LOCAL,
    SX_ITEM_SND_3D,
    SX_ITEM_SND_ATTACHED,
    SX_ITEM_ABOUT,
    SX_ITEM_COUNT
}

static const gSXItemText[SX_ITEM_COUNT][] = {
    "Spawn: Infernus (stock)",
    "Spawn: Infernus Mod - Lamborghini Huracan",
    "Spawn: Infernus Mod - Ferrari F40",
    "Spawn: Banshee with custom engine sound",
    "Map: Basecamp Mount Chiliad (custom DFF/TXD/COL)",
    "Map: Teleport to Basecamp entrance",
    "Map: Teleport to Basecamp ranger station",
    "Map: Teleport to Basecamp trailhead",
    "Skin: SEB custom skin",
    "Skin: Mari Rose (Dead or Alive)",
    "Weapon: M4A1 The Walking Dead skin",
    "Weapon: Deagle sounds like M4",
    "Weapon: Custom AK-47 gunshot sound",
    "FX: Large fire",
    "FX: Water fountain",
    "FX: Water hydrant spray",
    "FX: Factory smoke",
    "FX: Tear gas cloud",
    "FX: Explosion (one shot, visual only)",
    "PostFX: Film grain",
    "PostFX: Night vision",
    "PostFX: CCTV camera",
    "PostFX: Heat haze",
    "PostFX: Speed blur",
    "PostFX: Rain overlay",
    "Camera: Light shake",
    "Camera: Heavy shake",
    "Timecyc: Crimson sky preset",
    "Sound: Local SFX (UI chime)",
    "Sound: 3D Sound - alarm at your position",
    "Sound: 3D Sound - radio attached to you",
    "UI: About SAMPX"
};

static const gSXItemColor[SX_ITEM_COUNT][] = {
    "FF4D4DFF", "FF4D4DFF", "FF4D4DFF", "FF4D4DFF",
    "FFB020FF", "FFB020FF", "FFB020FF", "FFB020FF",
    "C77DFFFF", "C77DFFFF",
    "FF8FC8FF", "FF8FC8FF", "FF8FC8FF",
    "FF7A1AFF", "FF7A1AFF", "FF7A1AFF", "FF7A1AFF", "FF7A1AFF", "FF7A1AFF",
    "4DB8FFFF", "4DB8FFFF", "4DB8FFFF", "4DB8FFFF", "4DB8FFFF", "4DB8FFFF",
    "9AE66EFF", "9AE66EFF",
    "FF5FA2FF",
    "3DDBB0FF", "3DDBB0FF", "3DDBB0FF",
    "FFFFFFFF"
};

enum {
    SX_LABEL_ACTION,
    SX_LABEL_SPAWN,
    SX_LABEL_SHOW,
    SX_LABEL_APPLY,
    SX_LABEL_START,
    SX_LABEL_SWITCH
}

static const gSXItemLabel[SX_ITEM_COUNT] = {
    SX_LABEL_SPAWN, SX_LABEL_SPAWN, SX_LABEL_SPAWN, SX_LABEL_SPAWN,
    SX_LABEL_SHOW, SX_LABEL_ACTION, SX_LABEL_ACTION, SX_LABEL_ACTION,
    SX_LABEL_APPLY, SX_LABEL_APPLY,
    SX_LABEL_APPLY, SX_LABEL_SWITCH, SX_LABEL_SWITCH,
    SX_LABEL_START, SX_LABEL_START, SX_LABEL_START, SX_LABEL_START, SX_LABEL_START, SX_LABEL_ACTION,
    SX_LABEL_SWITCH, SX_LABEL_SWITCH, SX_LABEL_SWITCH, SX_LABEL_SWITCH, SX_LABEL_SWITCH, SX_LABEL_SWITCH,
    SX_LABEL_ACTION, SX_LABEL_ACTION,
    SX_LABEL_SWITCH,
    SX_LABEL_ACTION, SX_LABEL_START, SX_LABEL_START,
    SX_LABEL_ACTION
};

static const gSXLabelOff[][] = {"RUN", "SPAWN", "SHOW", "APPLY", "START", "OFF"};
static const gSXLabelOn[][] = {"RUN", "DESPAWN", "HIDE", "REMOVE", "STOP", "ON"};

static const gSXPostFx[][] = {"grain", "nightvision", "cctv", "heathaze", "speedfx", "rain"};
static const gSXEffects[][] = {"fire_large", "water_fountain", "water_hydrant", "WS_factorysmoke", "teargas"};

static const gSXMapModels[][] = {
    "bc_ranger", "bc_flagpole", "bc_restroom", "bc_shelter", "bc_entrance",
    "bc_trailhead", "bc_parking", "bc_campsites", "bc_utilities"
};

static const Float:gSXMapOffsets[][4] = {
    {-14.840, 6.312, -0.900, 300.0},
    {-21.450, -7.500, -0.300, 250.0},
    {4.100, 15.000, -0.750, 250.0},
    {3.540, -4.000, -0.650, 250.0},
    {-3.045, -25.264, -0.600, 300.0},
    {32.840, 17.146, -0.380, 250.0},
    {-10.500, 0.500, -0.400, 200.0},
    {-21.660, 14.619, -0.406, 200.0},
    {-0.948, -4.087, -1.000, 250.0}
};

new gSXCar[MAX_PLAYERS][4];
new gSXPage[MAX_PLAYERS];
new gSXPrevSkin[MAX_PLAYERS];
new gSXSkin[MAX_PLAYERS];
new gSXMapObject[MAX_PLAYERS][sizeof gSXMapModels];
new bool:gSXMapShown = true;
new bool:gSXFxOn[MAX_PLAYERS][sizeof gSXEffects];
new bool:gSXPostFxOn[MAX_PLAYERS][sizeof gSXPostFx];
new bool:gSXCrimson[MAX_PLAYERS];
new Float:gSXFxPos[MAX_PLAYERS][sizeof gSXEffects][3];
new bool:gSXAlarm[MAX_PLAYERS];
new Float:gSXAlarmPos[MAX_PLAYERS][3];
new bool:gSXRadio[MAX_PLAYERS];
new gSXRadioType[MAX_PLAYERS];
new gSXRadioTarget[MAX_PLAYERS];
new bool:gSXWeaponSwap;
new bool:gSXGunshot;

SX_FxHandle(ownerid, index)
{
    return SX_FX_BASE + ownerid * SX_FX_SLOTS + index;
}

SX_AlarmHandle(ownerid)
{
    return SX_SND_BASE + ownerid * 2;
}

SX_RadioHandle(ownerid)
{
    return SX_SND_BASE + ownerid * 2 + 1;
}

SX_SendWorldFx(targetid, ownerid, index)
{
    SX_CreateEffect(targetid, SX_FxHandle(ownerid, index), gSXEffects[index], gSXFxPos[ownerid][index][0], gSXFxPos[ownerid][index][1], gSXFxPos[ownerid][index][2], -1);
}

SX_SendAlarm(targetid, ownerid)
{
    SX_PlaySound(targetid, SX_AlarmHandle(ownerid), "sx_alarm.wav", gSXAlarmPos[ownerid][0], gSXAlarmPos[ownerid][1], gSXAlarmPos[ownerid][2], 45.0, 1.0, true);
}

SX_SendRadio(targetid, ownerid)
{
    SX_PlaySoundAttached(targetid, SX_RadioHandle(ownerid), "sx_radio.wav", gSXRadioType[ownerid], gSXRadioTarget[ownerid], 30.0, 1.0, true);
}

SX_SyncWorldFrom(targetid, ownerid)
{
    for (new i = 0; i < sizeof gSXEffects; i++) {
        if (gSXFxOn[ownerid][i]) SX_SendWorldFx(targetid, ownerid, i);
    }
    if (gSXAlarm[ownerid]) SX_SendAlarm(targetid, ownerid);
    if (gSXRadio[ownerid]) SX_SendRadio(targetid, ownerid);
}

SX_StopWorldOf(ownerid)
{
    for (new t = 0; t < MAX_PLAYERS; t++) {
        if (!SX_IsActive(t)) continue;
        for (new i = 0; i < sizeof gSXEffects; i++) {
            if (gSXFxOn[ownerid][i]) SX_StopEffect(t, SX_FxHandle(ownerid, i));
        }
        if (gSXAlarm[ownerid]) SX_StopSound(t, SX_AlarmHandle(ownerid));
        if (gSXRadio[ownerid]) SX_StopSound(t, SX_RadioHandle(ownerid));
    }
    for (new i = 0; i < sizeof gSXEffects; i++) gSXFxOn[ownerid][i] = false;
    gSXAlarm[ownerid] = false;
    gSXRadio[ownerid] = false;
}

SX_DestroyCar(playerid, slot)
{
    if (gSXCar[playerid][slot] == INVALID_VEHICLE_ID) return;
    SX_ResetVehicleVariant(gSXCar[playerid][slot]);
    DestroyVehicle(gSXCar[playerid][slot]);
    gSXCar[playerid][slot] = INVALID_VEHICLE_ID;
}

SX_SpawnCar(playerid, slot, modelid, const variant[] = "")
{
    SX_DestroyCar(playerid, slot);
    new Float:x, Float:y, Float:z, Float:a;
    if (IsPlayerInAnyVehicle(playerid)) {
        new current = GetPlayerVehicleID(playerid);
        GetVehiclePos(current, x, y, z);
        GetVehicleZAngle(current, a);
    } else {
        GetPlayerPos(playerid, x, y, z);
        GetPlayerFacingAngle(playerid, a);
    }
    x += 4.0 * floatcos(a, degrees);
    y += 4.0 * floatsin(a, degrees);
    new vehicleid = CreateVehicle(modelid, x, y, z + 0.5, a, 3, 1, -1);
    gSXCar[playerid][slot] = vehicleid;
    if (variant[0]) SX_SetVehicleVariant(vehicleid, variant);
    LinkVehicleToInterior(vehicleid, GetPlayerInterior(playerid));
    SetVehicleVirtualWorld(vehicleid, GetPlayerVirtualWorld(playerid));
    PutPlayerInVehicle(playerid, vehicleid, 0);
}

SX_Teleport(playerid, Float:x, Float:y, Float:z, Float:a)
{
    SetPlayerInterior(playerid, 0);
    if (IsPlayerInAnyVehicle(playerid) && GetPlayerState(playerid) == PLAYER_STATE_DRIVER) {
        new vehicleid = GetPlayerVehicleID(playerid);
        SetVehiclePos(vehicleid, x, y, z + 0.5);
        SetVehicleZAngle(vehicleid, a);
        LinkVehicleToInterior(vehicleid, 0);
    } else {
        SetPlayerPos(playerid, x, y, z);
        SetPlayerFacingAngle(playerid, a);
    }
    SetCameraBehindPlayer(playerid);
}

SX_FrontPosition(playerid, Float:distance, &Float:x, &Float:y, &Float:z)
{
    new Float:a;
    GetPlayerPos(playerid, x, y, z);
    GetPlayerFacingAngle(playerid, a);
    x += distance * floatsin(-a, degrees);
    y += distance * floatcos(-a, degrees);
}

bool:SX_ItemActive(playerid, item)
{
    switch (item) {
        case SX_ITEM_INFERNUS .. SX_ITEM_BANSHEE: return gSXCar[playerid][item - SX_ITEM_INFERNUS] != INVALID_VEHICLE_ID;
        case SX_ITEM_MAP_OBJECTS: return gSXMapShown;
        case SX_ITEM_SKIN_SEB: return gSXSkin[playerid] == SX_SKIN_SEB;
        case SX_ITEM_SKIN_MARIE: return gSXSkin[playerid] == SX_SKIN_MARIE;
        case SX_ITEM_WEP_M4: return SX_HasPlayerWeaponSkin(playerid, SX_WSKIN_M4_TWD);
        case SX_ITEM_WEP_SWAP: return gSXWeaponSwap;
        case SX_ITEM_WEP_GUNSHOT: return gSXGunshot;
        case SX_ITEM_FX_FIRE .. SX_ITEM_FX_TEARGAS: return gSXFxOn[playerid][item - SX_ITEM_FX_FIRE];
        case SX_ITEM_PFX_GRAIN .. SX_ITEM_PFX_RAIN: return gSXPostFxOn[playerid][item - SX_ITEM_PFX_GRAIN];
        case SX_ITEM_TCYC_CRIMSON: return gSXCrimson[playerid];
        case SX_ITEM_SND_3D: return gSXAlarm[playerid];
        case SX_ITEM_SND_ATTACHED: return gSXRadio[playerid];
    }
    return false;
}

SX_PageCount()
{
    return (SX_ITEM_COUNT + SX_ROWS - 1) / SX_ROWS;
}

SX_RefreshMenu(playerid)
{
    new props[160], first = gSXPage[playerid] * SX_ROWS;
    for (new row = 0; row < SX_ROWS; row++) {
        new item = first + row;
        if (item >= SX_ITEM_COUNT) {
            SX_UISet(playerid, SX_UI_ROW + row, "visible|0");
            SX_UISet(playerid, SX_UI_ACCENT + row, "visible|0");
            SX_UISet(playerid, SX_UI_STATUS + row, "visible|0");
            continue;
        }
        format(props, sizeof props, "visible|1|text|    %s", gSXItemText[item]);
        SX_UISet(playerid, SX_UI_ROW + row, props);
        format(props, sizeof props, "visible|1|color|%s", gSXItemColor[item]);
        SX_UISet(playerid, SX_UI_ACCENT + row, props);
        new label = gSXItemLabel[item];
        if (label != SX_LABEL_ACTION && SX_ItemActive(playerid, item)) format(props, sizeof props, "visible|1|text|%s|color|FF6B6BFF", gSXLabelOn[label]);
        else if (label == SX_LABEL_ACTION) format(props, sizeof props, "visible|1|text|%s|color|8A8F98FF", gSXLabelOff[label]);
        else format(props, sizeof props, "visible|1|text|%s|color|E6E6E6FF", gSXLabelOff[label]);
        SX_UISet(playerid, SX_UI_STATUS + row, props);
    }
    format(props, sizeof props, "text|Page %d / %d", gSXPage[playerid] + 1, SX_PageCount());
    SX_UISet(playerid, SX_UI_PAGE, props);
}

SX_ShowMenu(playerid)
{
    new props[200];
    SX_UIClear(playerid);
    SX_UICreate(playerid, SX_UI_ROOT, -1, "panel", "ax|0.5|ay|0.5|px|0.5|py|0.5|w|780|h|660|color|12090AF2|alpha|0");
    SX_UICreate(playerid, 3, SX_UI_ROOT, "panel", "ax|0|ay|0|w|780|h|72|color|B3121AFF");
    SX_UICreate(playerid, 8, SX_UI_ROOT, "panel", "ax|0|ay|0|y|72|w|780|h|3|color|FF3B3BFF");
    SX_UICreate(playerid, 4, SX_UI_ROOT, "text", "ax|0|ay|0|x|28|y|14|w|420|h|46|font|3|size|40|text|SAMPX MENU|shadow|0|color|FFFFFFFF");
    SX_UICreate(playerid, 5, SX_UI_ROOT, "text", "ax|1|ay|0|px|1|x|-28|y|26|w|260|h|26|font|2|size|19|align|r|text|by AufaaaQ|shadow|0|color|FFD0D0FF");
    SX_UICreate(playerid, 6, SX_UI_ROOT, "text", "ax|0|ay|0|x|28|y|88|w|724|h|24|font|1|size|18|shadow|0|color|E8B4B4FF|text|Pick a feature to test it live. Players without the plugin keep stock SA-MP.");
    for (new row = 0; row < SX_ROWS; row++) {
        new y = 124 + row * 44;
        format(props, sizeof props, "ax|0|ay|0|x|28|y|%d|w|6|h|38|color|FFFFFFFF", y);
        SX_UICreate(playerid, SX_UI_ACCENT + row, SX_UI_ROOT, "panel", props);
        format(props, sizeof props, "ax|0|ay|0|x|38|y|%d|w|714|h|38|color|2A1214FF|hover|8E1A20FF|font|1|size|19|fill|FFFFFFFF|text| ", y);
        SX_UICreate(playerid, SX_UI_ROW + row, SX_UI_ROOT, "button", props);
        format(props, sizeof props, "ax|0|ay|0|x|612|y|%d|w|124|h|24|font|2|size|17|align|r|shadow|0|color|8A8F98FF|text| ", y + 9);
        SX_UICreate(playerid, SX_UI_STATUS + row, SX_UI_ROOT, "text", props);
    }
    SX_UICreate(playerid, SX_UI_PREV, SX_UI_ROOT, "button", "ax|0|ay|1|py|1|x|28|y|-24|w|140|h|42|color|3A1A1CFF|hover|8E1A20FF|font|2|size|18|align|c|text|< PREV");
    SX_UICreate(playerid, SX_UI_PAGE, SX_UI_ROOT, "text", "ax|0|ay|1|py|1|x|340|y|-33|w|232|h|24|font|2|size|18|align|c|shadow|0|color|FFD0D0FF|text| ");
    SX_UICreate(playerid, SX_UI_NEXT, SX_UI_ROOT, "button", "ax|0|ay|1|py|1|x|180|y|-24|w|140|h|42|color|3A1A1CFF|hover|8E1A20FF|font|2|size|18|align|c|text|NEXT >");
    SX_UICreate(playerid, SX_UI_CLOSE, SX_UI_ROOT, "button", "ax|1|ay|1|px|1|py|1|x|-28|y|-24|w|160|h|42|color|C0141CFF|hover|E0242CFF|font|2|size|18|align|c|text|CLOSE");
    SX_RefreshMenu(playerid);
    SX_UIFade(playerid, SX_UI_ROOT, 1.0, 200);
    SX_UICursor(playerid, true);
}

SX_ShowAbout(playerid)
{
    SX_UIClear(playerid);
    SX_UICreate(playerid, SX_UI_ROOT, -1, "panel", "ax|0.5|ay|0.5|px|0.5|py|0.5|w|640|h|440|color|12090AF2|alpha|0");
    SX_UICreate(playerid, 3, SX_UI_ROOT, "panel", "ax|0|ay|0|w|640|h|6|color|C0141CFF");
    SX_UICreate(playerid, 4, SX_UI_ROOT, "text", "ax|0|ay|0|x|32|y|28|w|400|h|50|font|3|size|44|text|SAMPX|shadow|0|color|FFFFFFFF");
    SX_UICreate(playerid, 5, SX_UI_ROOT, "text", "ax|1|ay|0|px|1|x|-32|y|40|w|260|h|30|font|2|size|20|align|r|text|by AufaaaQ|shadow|0|color|FF4D4DFF");
    SX_UICreate(playerid, 6, SX_UI_ROOT, "text", "ax|0|ay|0|x|32|y|84|w|576|h|26|font|1|size|20|text|Client plugin for SA-MP 0.3.7-R1 and 0.3.DL|shadow|0|color|E8B4B4FF");
    SX_UICreate(playerid, 9, SX_UI_ROOT, "panel", "ax|0|ay|0|x|32|y|122|w|576|h|2|color|FFFFFF22");
    SX_UICreate(playerid, 10, SX_UI_ROOT, "text", "ax|0|ay|0|x|32|y|140|w|576|h|190|font|1|size|21|shadow|0|color|F2E6E6FF|text|- Custom skins, vehicles, mods and mappings streamed from the server~n~- One base vehicle can carry many mods at once~n~- Server timecyc presets and GTA SA post effects~n~- Synced 3D sounds, custom weapon and engine audio~n~- Native responsive UI, no CEF and no launcher required");
    SX_UICreate(playerid, 11, SX_UI_ROOT, "panel", "ax|0|ay|1|py|1|x|32|y|-32|w|200|h|40|color|1E8E3EFF");
    if (SX_GetClient(playerid) == SX_CLIENT_03DL) SX_UICreate(playerid, 12, 11, "text", "ax|0|ay|0|y|9|w|200|h|24|font|2|size|18|align|c|shadow|0|color|FFFFFFFF|text|ACTIVE - 0.3.DL");
    else SX_UICreate(playerid, 12, 11, "text", "ax|0|ay|0|y|9|w|200|h|24|font|2|size|18|align|c|shadow|0|color|FFFFFFFF|text|ACTIVE - 0.3.7-R1");
    SX_UICreate(playerid, SX_UI_BACK, SX_UI_ROOT, "button", "ax|1|ay|1|px|1|py|1|x|-32|y|-32|w|160|h|40|color|C0141CFF|hover|E0242CFF|font|2|size|18|text|BACK|align|c");
    SX_UIFade(playerid, SX_UI_ROOT, 1.0, 200);
    SX_UICursor(playerid, true);
}

SX_ShowCredits(playerid)
{
    SX_UIClear(playerid);
    SX_UICreate(playerid, SX_UI_ROOT, -1, "panel", "ax|0.5|ay|0.5|px|0.5|py|0.5|w|640|h|400|color|12090AF2|alpha|0");
    SX_UICreate(playerid, 3, SX_UI_ROOT, "panel", "ax|0|ay|0|w|640|h|64|color|B3121AFF");
    SX_UICreate(playerid, 4, SX_UI_ROOT, "text", "ax|0|ay|0|x|28|y|12|w|400|h|42|font|3|size|36|text|CREDITS|shadow|0|color|FFFFFFFF");
    SX_UICreate(playerid, 5, SX_UI_ROOT, "text", "ax|0|ay|0|x|28|y|86|w|544|h|30|font|2|size|22|shadow|0|color|FF4D4DFF|text|SAMPX client plugin");
    SX_UICreate(playerid, 6, SX_UI_ROOT, "text", "ax|0|ay|0|x|28|y|120|w|584|h|190|font|1|size|20|shadow|0|color|F2E6E6FF|text|Design and development: AufaaaQ~n~Basecamp Mount Chiliad mapping: Red County MTA~n~Vehicle mods: Lamborghini Huracan, Ferrari F40~n~Skin: Mari Rose (DOA)  -  Weapon: M4A1 TWD by N4SPEED~n~Built with plugin-sdk, safetyhook and BASS");
    SX_UICreate(playerid, SX_UI_CLOSE, SX_UI_ROOT, "button", "ax|1|ay|1|px|1|py|1|x|-28|y|-28|w|160|h|42|color|C0141CFF|hover|E0242CFF|font|2|size|18|text|CLOSE|align|c");
    SX_UIFade(playerid, SX_UI_ROOT, 1.0, 200);
    SX_UICursor(playerid, true);
}

SX_CloseUI(playerid)
{
    SX_UICursor(playerid, false);
    SX_UIClear(playerid);
}

SX_SetMapVisible(playerid, bool:visible)
{
    for (new i = 0; i < sizeof gSXMapModels; i++) {
        if (gSXMapObject[playerid][i] != INVALID_OBJECT_ID) {
            DestroyPlayerObject(playerid, gSXMapObject[playerid][i]);
            gSXMapObject[playerid][i] = INVALID_OBJECT_ID;
        }
        if (visible) {
            gSXMapObject[playerid][i] = CreatePlayerObject(playerid, SX_MAP_CARRIER + i,
                SX_MAP_X + gSXMapOffsets[i][0], SX_MAP_Y + gSXMapOffsets[i][1], SX_MAP_Z + gSXMapOffsets[i][2], 0.0, 0.0, 0.0, gSXMapOffsets[i][3]);
        }
    }
}

SX_SetMapVisibleAll(bool:visible)
{
    gSXMapShown = visible;
    for (new i = 0; i < MAX_PLAYERS; i++) {
        if (IsPlayerConnected(i)) SX_SetMapVisible(i, visible);
    }
}

SX_ToggleSkin(playerid, skinid)
{
    if (gSXSkin[playerid] == skinid) {
        gSXSkin[playerid] = 0;
        SetPlayerSkin(playerid, gSXPrevSkin[playerid]);
        return;
    }
    if (!gSXSkin[playerid]) gSXPrevSkin[playerid] = GetPlayerSkin(playerid);
    gSXSkin[playerid] = skinid;
    SetPlayerSkin(playerid, skinid);
}

SX_ToggleCar(playerid, item, modelid, const variant[] = "")
{
    new slot = item - SX_ITEM_INFERNUS;
    if (gSXCar[playerid][slot] != INVALID_VEHICLE_ID) SX_DestroyCar(playerid, slot);
    else SX_SpawnCar(playerid, slot, modelid, variant);
}

SX_RunItem(playerid, item)
{
    new Float:x, Float:y, Float:z;
    switch (item) {
        case SX_ITEM_INFERNUS: SX_ToggleCar(playerid, item, SX_INFERNUS);
        case SX_ITEM_HURACAN: SX_ToggleCar(playerid, item, SX_INFERNUS, SX_VARIANT_HURACAN);
        case SX_ITEM_F40: SX_ToggleCar(playerid, item, SX_INFERNUS, SX_VARIANT_F40);
        case SX_ITEM_BANSHEE: SX_ToggleCar(playerid, item, SX_BANSHEE);
        case SX_ITEM_MAP_OBJECTS: SX_SetMapVisibleAll(!gSXMapShown);
        case SX_ITEM_MAP_BASECAMP: SX_Teleport(playerid, -2386.0, -2232.0, 33.3, 0.0);
        case SX_ITEM_MAP_RANGER: SX_Teleport(playerid, -2400.8, -2203.0, 33.3, 0.0);
        case SX_ITEM_MAP_TRAILHEAD: SX_Teleport(playerid, -2353.2, -2190.0, 33.3, 0.0);
        case SX_ITEM_SKIN_SEB: SX_ToggleSkin(playerid, SX_SKIN_SEB);
        case SX_ITEM_SKIN_MARIE: SX_ToggleSkin(playerid, SX_SKIN_MARIE);
        case SX_ITEM_WEP_M4: {
            if (SX_HasPlayerWeaponSkin(playerid, SX_WSKIN_M4_TWD)) SX_ResetPlayerWeaponSkin(playerid, SX_M4_MODEL);
            else {
                SX_SetPlayerWeaponSkin(playerid, SX_WSKIN_M4_TWD);
                GivePlayerWeapon(playerid, WEAPON_M4, 300);
            }
        }
        case SX_ITEM_WEP_SWAP: {
            gSXWeaponSwap = !gSXWeaponSwap;
            SX_RegisterWeaponSwap(WEAPON_DEAGLE, gSXWeaponSwap ? WEAPON_M4 : -1);
            if (gSXWeaponSwap) GivePlayerWeapon(playerid, WEAPON_DEAGLE, 100);
        }
        case SX_ITEM_WEP_GUNSHOT: {
            gSXGunshot = !gSXGunshot;
            if (gSXGunshot) {
                SX_RegisterWeaponSound(WEAPON_AK47, "sx_gunshot.wav", 70.0, 1.0);
                GivePlayerWeapon(playerid, WEAPON_AK47, 300);
            } else SX_RegisterWeaponSound(WEAPON_AK47, "", 70.0, 1.0);
        }
        case SX_ITEM_FX_FIRE .. SX_ITEM_FX_TEARGAS: {
            new index = item - SX_ITEM_FX_FIRE;
            gSXFxOn[playerid][index] = !gSXFxOn[playerid][index];
            if (gSXFxOn[playerid][index]) {
                SX_FrontPosition(playerid, 6.0, x, y, z);
                gSXFxPos[playerid][index][0] = x;
                gSXFxPos[playerid][index][1] = y;
                gSXFxPos[playerid][index][2] = z - 1.0;
            }
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (!SX_IsActive(t)) continue;
                if (gSXFxOn[playerid][index]) SX_SendWorldFx(t, playerid, index);
                else SX_StopEffect(t, SX_FxHandle(playerid, index));
            }
        }
        case SX_ITEM_FX_EXPLOSION: {
            SX_FrontPosition(playerid, 8.0, x, y, z);
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (SX_IsActive(t)) SX_CreateEffect(t, SX_FxHandle(playerid, SX_FX_SLOTS - 1), "explosion_large", x, y, z - 1.0, 4000);
            }
        }
        case SX_ITEM_PFX_GRAIN .. SX_ITEM_PFX_RAIN: {
            new index = item - SX_ITEM_PFX_GRAIN;
            gSXPostFxOn[playerid][index] = !gSXPostFxOn[playerid][index];
            SX_SetPostFX(playerid, gSXPostFx[index], gSXPostFxOn[playerid][index] ? 1 : 0);
        }
        case SX_ITEM_SHAKE_LIGHT: SX_ShakeCamera(playerid, 0.04);
        case SX_ITEM_SHAKE_HEAVY: SX_ShakeCamera(playerid, 0.18);
        case SX_ITEM_TCYC_CRIMSON: {
            gSXCrimson[playerid] = !gSXCrimson[playerid];
            if (gSXCrimson[playerid]) SX_SetTimecyc(playerid, "tc_crimson.dat");
            else SX_SetTimecyc(playerid, "");
        }
        case SX_ITEM_SND_LOCAL: SX_PlaySound(playerid, SX_SND_CHIME, "sx_chime.wav");
        case SX_ITEM_SND_3D: {
            gSXAlarm[playerid] = !gSXAlarm[playerid];
            if (gSXAlarm[playerid]) {
                GetPlayerPos(playerid, gSXAlarmPos[playerid][0], gSXAlarmPos[playerid][1], gSXAlarmPos[playerid][2]);
                SendCustomMessage(playerid, "SAMPX", "3D alarm placed here. Everyone nearby can hear it.");
            }
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (!SX_IsActive(t)) continue;
                if (gSXAlarm[playerid]) SX_SendAlarm(t, playerid);
                else SX_StopSound(t, SX_AlarmHandle(playerid));
            }
        }
        case SX_ITEM_SND_ATTACHED: {
            gSXRadio[playerid] = !gSXRadio[playerid];
            if (gSXRadio[playerid]) {
                if (IsPlayerInAnyVehicle(playerid)) {
                    gSXRadioType[playerid] = SX_ATTACH_VEHICLE;
                    gSXRadioTarget[playerid] = GetPlayerVehicleID(playerid);
                } else {
                    gSXRadioType[playerid] = SX_ATTACH_PLAYER;
                    gSXRadioTarget[playerid] = playerid;
                }
            }
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (!SX_IsActive(t)) continue;
                if (gSXRadio[playerid]) SX_SendRadio(t, playerid);
                else SX_StopSound(t, SX_RadioHandle(playerid));
            }
        }
        case SX_ITEM_ABOUT: {
            SX_ShowAbout(playerid);
            return;
        }
    }
    SX_RefreshMenu(playerid);
}

SX_LoadBasecamp()
{
    new dff[64], col[64];
    for (new i = 0; i < sizeof gSXMapModels; i++) {
        format(dff, sizeof dff, "%s.dff", gSXMapModels[i]);
        format(col, sizeof col, "%s.col", gSXMapModels[i]);
        SX_AddCarrierObject(SX_MAP_CARRIER + i, dff, SX_MAP_TXD, col, gSXMapOffsets[i][3]);
    }
}

SX_RemoveBasecampWorld(playerid)
{
    RemoveBuildingForPlayer(playerid, 3281, -2384.0, -2203.0, 33.3, 30.0);
    RemoveBuildingForPlayer(playerid, 18275, -2376.12, -2196.25, 34.54, 5.0);
    RemoveBuildingForPlayer(playerid, 18274, -2412.53, -2183.47, 32.28, 5.0);
}

public OnFilterScriptInit()
{
    SX_SetAssetURL("http://127.0.0.1:8080/");
    SX_AddCarrierSkin(SX_SKIN_SEB, "SEB.dff", "SEB.txd");
    SX_AddCarrierSkin(SX_SKIN_MARIE, "marie_doa.dff", "marie_doa.txd");
    SX_AddWeaponSkin(SX_WSKIN_M4_TWD, SX_M4_MODEL, "m4a1_twd.dff", "m4a1_twd.txd");
    SX_AddVehicleVariant(SX_VARIANT_HURACAN, SX_INFERNUS, "lamborghini_huracan.dff", "lamborghini_huracan.txd");
    SX_AddVehicleVariant(SX_VARIANT_F40, SX_INFERNUS, "ferrari_f40.dff", "ferrari_f40.txd");
    SX_RegisterEngineSound(SX_BANSHEE, "sx_engine.wav", 50.0, 1.0, 0.7, 2.2, true);
    SX_AddFile("sx_chime.wav");
    SX_AddFile("sx_alarm.wav");
    SX_AddFile("sx_radio.wav");
    SX_AddFile("sx_gunshot.wav");
    SX_AddFile("tc_crimson.dat");
    SX_LoadBasecamp();
    for (new i = 0; i < MAX_PLAYERS; i++) {
        for (new s = 0; s < sizeof gSXCar[]; s++) gSXCar[i][s] = INVALID_VEHICLE_ID;
    }
    print("[sxtest] loaded");
    return 1;
}

public OnPlayerConnect(playerid)
{
    gSXPage[playerid] = 0;
    gSXPrevSkin[playerid] = 0;
    gSXSkin[playerid] = 0;
    gSXCrimson[playerid] = false;
    gSXAlarm[playerid] = false;
    gSXRadio[playerid] = false;
    for (new i = 0; i < sizeof gSXPostFx; i++) gSXPostFxOn[playerid][i] = false;
    for (new i = 0; i < sizeof gSXEffects; i++) gSXFxOn[playerid][i] = false;
    for (new i = 0; i < sizeof gSXMapModels; i++) gSXMapObject[playerid][i] = INVALID_OBJECT_ID;
    SX_RemoveBasecampWorld(playerid);
    SX_SetMapVisible(playerid, gSXMapShown);
    return 1;
}

public OnPlayerDisconnect(playerid, reason)
{
    for (new s = 0; s < sizeof gSXCar[]; s++) SX_DestroyCar(playerid, s);
    SX_StopWorldOf(playerid);
    SX_SetMapVisible(playerid, false);
    return 1;
}

public SX_OnPlayerReady(playerid, client)
{
    if (client == SX_CLIENT_03DL) SendCustomMessage(playerid, "SAMPX", "Client plugin is active (0.3.DL). Type /sxmenu to explore.");
    else SendCustomMessage(playerid, "SAMPX", "Client plugin is active (0.3.7-R1). Type /sxmenu to explore.");
    printf("[sxtest] player %d ready (client %d)", playerid, client);
    for (new o = 0; o < MAX_PLAYERS; o++) {
        if (IsPlayerConnected(o)) SX_SyncWorldFrom(playerid, o);
    }
    return 1;
}

public SX_OnPlayerFileStatus(playerid, const file[], success)
{
    if (!success) printf("[sxtest] player %d failed to download %s", playerid, file);
    return 1;
}

public SX_OnPlayerUIClick(playerid, elementid)
{
    switch (elementid) {
        case SX_UI_CLOSE: SX_CloseUI(playerid);
        case SX_UI_BACK: SX_ShowMenu(playerid);
        case SX_UI_PREV: {
            gSXPage[playerid] = (gSXPage[playerid] + SX_PageCount() - 1) % SX_PageCount();
            SX_RefreshMenu(playerid);
        }
        case SX_UI_NEXT: {
            gSXPage[playerid] = (gSXPage[playerid] + 1) % SX_PageCount();
            SX_RefreshMenu(playerid);
        }
        case SX_UI_ROW .. SX_UI_ROW + SX_ROWS - 1: {
            new item = gSXPage[playerid] * SX_ROWS + (elementid - SX_UI_ROW);
            if (item < SX_ITEM_COUNT) SX_RunItem(playerid, item);
        }
    }
    return 1;
}

public OnPlayerCommandText(playerid, cmdtext[])
{
    if (!strcmp(cmdtext, "/sxinfo", true)) {
        if (!SX_IsActive(playerid)) {
            SendCustomMessage(playerid, "SAMPX", "Client plugin is not active, you are using stock SA-MP.");
            return 1;
        }
        if (SX_GetClient(playerid) == SX_CLIENT_03DL) SendCustomMessage(playerid, "SAMPX", "Client plugin is active on 0.3.DL.");
        else SendCustomMessage(playerid, "SAMPX", "Client plugin is active on 0.3.7-R1.");
        SendCustomMessage(playerid, "SAMPX", "Commands: /sxmenu (feature menu), /sxcredit (credits).");
        return 1;
    }
    if (!strcmp(cmdtext, "/sxcredit", true)) {
        if (!SX_IsActive(playerid)) {
            SendCustomMessage(playerid, "SAMPX", "SAMPX client plugin by AufaaaQ.");
            return 1;
        }
        SX_ShowCredits(playerid);
        return 1;
    }
    if (!strcmp(cmdtext, "/sxmenu", true)) {
        if (!SX_IsActive(playerid)) {
            SendCustomMessage(playerid, "SAMPX", "The menu needs the SAMPX client plugin.");
            return 1;
        }
        SX_ShowMenu(playerid);
        return 1;
    }
    return 0;
}
