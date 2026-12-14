# sampx

client-side asi plugin for sa-mp 0.3.7-r1 and 0.3.dl-r1, built on plugin-sdk, samp-api and
safetyhook. it lets the server stream custom content to players at runtime: models, collision,
animations, audio, timecyc, particle fx and a native ui layer. original gta files are never touched,
every asset is downloaded into `sampx_cache` and loaded from memory.

players without the plugin fall back to stock models and the gamemode keeps working as usual.

this started as a tool for my own server. it's stable enough to use, but expect some rough edges.

## features

custom models

- skins: carrier replacement (`SX_AddCarrierSkin`), or native `AddCharModel` ids on 0.3.dl
  (`SX_AddCharModel`)
- vehicles: global carrier replacement (`SX_AddVehicleModel`), or per-vehicle variants where the
  custom model and the stock model coexist on the same id (`SX_AddVehicleVariant`,
  `SX_SetVehicleVariant`, `SX_CreateVehicleVariant`)
- vehicle handling: map a model to another model's handling entry (`SX_RegisterVehicleHandling`)
- weapons: global weapon model replacement (`SX_AddWeaponModel`), or per-player weapon skins synced
  to every client (`SX_AddWeaponSkin`, `SX_SetPlayerWeaponSkin`, `SX_ResetPlayerWeaponSkin`)
- objects: dff + txd + col with a custom draw distance (`SX_AddCarrierObject`), or native
  `AddSimpleModel` on 0.3.dl (`SX_AddSimpleModel`)
- custom mapping: spawn a custom model with its collision at fixed coordinates (`SX_AddCustomMapping`)
- optional models: per-player toggleable model packs (`SX_AddOptionalModel`, `SX_EnableModel`,
  `SX_DisableModel`)

animations

- load external ifp files into `CAnimManager` (`SX_RegisterIFP`)
- play anims on a ped for one client or all clients (`SX_PlayAnim`, `SX_PlayAnimForAll`,
  `SX_StopAnimForAll`)
- looping object anims, e.g. a waving flag (`SX_RegisterObjectAnim`)

audio (bass)

- per-weapon gunshot override (`SX_RegisterWeaponSound`)
- weapon sound swap, weapon a uses weapon b's audio (`SX_RegisterWeaponSwap`)
- per-model engine loop with rpm-driven pitch (`SX_RegisterEngineSound`)
- vehicle audio swap (`SX_RegisterVehicleSwap`)
- 2d or positional 3d sounds (`SX_PlaySound`)
- 3d sounds attached to a player, vehicle or object (`SX_PlaySoundAttached`)

world and screen

- timecyc override, global or per player (`SX_SetDefaultTimecyc`, `SX_SetTimecyc`)
- particle fx through `FxManager`, at a position or attached to an entity (`SX_CreateEffect`,
  `SX_AttachEffect`)
- post fx: nightvision, heathaze, grain, cctv, speedfx, darkness, radiosity, rain (`SX_SetPostFX`)
- camera shake (`SX_ShakeCamera`)

ui

- native renderer on top of `CSprite2d` / `CFont`: panel, text, sprite, button and bar elements with
  anchor/pivot layout, fades, cursor and click callbacks (`SX_UICreate`, `SX_UISet`, `SX_UIFade`,
  `SX_UICursor`, `SX_OnPlayerUIClick`)

supported file types: `.dff .txd .col .ifp .dat .wav .mp3 .ogg`

## repository layout

```
client/            sampx.asi source (pc)
android/           libsampx.so source, aml mod for gta sa android (experimental)
android/resamp/    lua loader for the ReSAMP build (libsampx_resamp.so, AL Loader)
server/omp/        native open.mp component (sampx.dll / sampx.so, includes http server)
server/sampx_http/ optional legacy sa-mp server plugin, serves assets over tcp on the game port
pawn/sampx.inc     pawn api (dual-mode: open.mp native + legacy sa-mp)
examples/          sxtest.pwn, demo filterscript (/sxmenu)
tools/             generates sample sounds and a timecyc preset
docs/              wire protocol reference
```

prebuilt `sampx.asi` and `sampx_http.dll` are published under releases together with the demo assets.

## how it works

1. on connect, client and server run a handshake. server to client messages go through
   `SendClientMessage` with a `#SX:` prefix and are filtered out in a hook on `CChat::AddMessage`,
   so they never reach the chat box. client to server messages are `/sx` commands that pawn.raknet
   intercepts before `OnPlayerCommandText`.
2. the server sends the asset url and the file manifest (name, version, size).
3. the client downloads missing or outdated files into `sampx_cache/<version>_<name>`, then builds
   the models in memory.

gta sa has a fixed model id range, so custom models are applied on top of existing "carrier" ids.
vehicle variants swap the model per vehicle around `CVehicle::SetupRender` /
`ResetAfterRender`, and weapon skins hook `CPed::AddWeaponModel` per ped, which is why a custom car or
gun can exist next to the stock one.

full message list is in [docs/protocol.md](docs/protocol.md).

## asset hosting

two options, pick one depending on your hosting.

http: serve the asset folder from any web server and set the base url.

```pawn
SX_SetAssetURL("https://yourdomain.com/sampx/");
```

for local testing, `python -m http.server 8080` inside the asset folder is enough.

server plugin: load `sampx_http` as a regular samp plugin. it listens on tcp on the same port number
as the game server (samp itself only binds udp), so no external web server is required. the host
must allow inbound tcp on that port.

```
plugins pawnraknet sampx_http
```

```pawn
SX_SetAssetURL("http://your.server.ip:7777/");
```

configuration lives in `plugins/sampx_http.cfg` (port, folder, connection limits). only `GET` /
`HEAD` on plain files inside the configured folder are served, no directory listing, no path
traversal, no hidden files.

## server setup

### open.mp (recommended)

copy `sampx.dll` (windows) or `sampx.so` (linux) into your server's `components/` folder and
`pawn/sampx.inc` into `qawno/include/`. no `pawn.raknet` or `sampx_http` plugin is required —
the component handles `/sx` protocol commands, state sync, and embedded http asset hosting natively.

include order in your gamemode/filterscript:

```pawn
#include <open.mp>
#include <sampx>
```

optional `config.json` settings (auto-populated with defaults on first boot):

```json
{
  "sampx": {
    "asset_url": "",
    "http": {
      "enabled": true,
      "port": 7777,
      "dir": "sampx_assets",
      "max_connections": 64,
      "max_per_ip": 4
    }
  }
}
```

### sa-mp legacy

requires [pawn.raknet](https://github.com/katursis/Pawn.RakNet). include order:

```pawn
#include <a_samp>
#include <Pawn.RakNet>
#include <sampx>
```

minimal example:

```pawn
public OnGameModeInit()
{
    SX_SetAssetURL("http://127.0.0.1:8080/");
    SX_AddVehicleVariant("huracan", 411, "huracan.dff", "huracan.txd");
    SX_AddWeaponSkin("m4_custom", 356, "m4_custom.dff", "m4_custom.txd");
    SX_RegisterEngineSound(429, "engine.wav", 50.0, 1.0, 0.7, 2.2, true);
    SX_AddFile("chime.wav");
    return 1;
}

public SX_OnPlayerReady(playerid, client)
{
    SX_PlaySound(playerid, 1, "chime.wav");
    return 1;
}
```

`SX_OnPlayerReady` fires once the client finished the handshake. use `SX_IsActive(playerid)` to
branch between the custom path and the fallback path.

`examples/sxtest.pwn` covers most of the api and is the best reference. it also includes
[nex-ac](https://github.com/NexiusTailer/Nex-AC) because that's what my server runs, remove the include
if you don't use it.

## client setup

1. an asi loader is required (most sa-mp modpacks ship one).
2. copy `sampx.asi` into the gta san andreas folder.
3. connect to the server, assets are fetched automatically.

runtime log is written to `sampx.log` in the gta folder.

## building

client requirements: visual studio 2022 with the x86 c++ toolset, cmake 3.20+, and a built
[plugin-sdk](https://github.com/DK22Pac/plugin-sdk) (release, win32, producing
`output/lib/Plugin.lib`). samp-api is fetched by cmake.

```
cmake -S client -B client/build -A Win32 -DPLUGIN_SDK_DIR=C:/dev/plugin-sdk
cmake --build client/build --config Release
```

release only, samp-api struct layouts differ in debug builds.

open.mp component:

```
cmake -S server/omp -B server/omp/build -A Win32
cmake --build server/omp/build --config Release
```

sampx_http (legacy sa-mp): `build.bat` on windows (vs 2022 build tools), `build_linux.sh` on linux (g++-multilib).

## android (aml)

`android/` is an experimental port that builds `libsampx.so` as an
[androidmodloader](https://github.com/RusJJ/AndroidModLoader) mod. it speaks the same protocol, so
the server side doesn't change. android clients identify as `SX_CLIENT_ANDROID`.

status: experimental.

supported on android right now:

- asset download over `http://`. an `https://` asset url is retried as `http://`, so the host has
  to answer without ssl. a download has to match its `Content-Length`, and a cached `.dff` / `.txd`
  / `.col` whose chunks run past the end of the file (a download that was cut short) is fetched
  again
- global model replacement: skins, vehicles, weapons, objects with collision and draw distance
- timecyc override
- world particle fx, post fx flags, camera shake
- per-vehicle variants and per-player weapon skins
- engine sounds, weapon sounds and swaps, positional and attached sounds, attached fx

the sa-mp client's player/vehicle pools differ per android client, so the server include sends
android clients `me|playerid` after `ack`, a hint as soon as a tracked entity streams in, and every
`SX_HINT_INTERVAL` ms (500) the entities that moved more than 3 m, with a full refresh every
`SX_HINT_FULL_EVERY` ticks. each hint is an
`ent|p,id,vehicle,x,y,z|v,id,model,x,y,z,engine|o,id,0,x,y,z` line for streamed players with weapon
skins, vehicles with a variant or engine sound, and targets of attached sounds and fx. the mod maps
each hint to the nearest gta pool entity. audio uses the client's `libbass.so` when present and
falls back to aml audio (volume only).

far variant vehicles fall back to the stock model when many are around (`[variants] low_render`).
the mod builds for armeabi-v7a (client James, `libsamp.so`) and arm64-v8a (client Alyn,
`libAlyn_SAMPMOBILE.so`); `[samp] library = auto` picks the loaded client.

not ported yet: animations and the ui layer.

### sa-mp client bridge

there's no single sa-mp android client, and each build has its own `libsamp.so`. the bridge needs two
functions from it: the one that adds a line to the chat, and the one that sends a chat command. you
set them in the aml config (`android/sampx.ini.example` shows the keys):

| key | meaning |
|-----|---------|
| `library` | name of the client library, default `libsamp.so` |
| `chat_symbol` / `chat_offset` | exported symbol or hex offset of the add-chat-message function |
| `chat_args` | its signature: `this_text`, `this_color_text`, `this_text_color` or `text` |
| `send_symbol` / `send_offset` | symbol or hex offset of the send-command function |
| `send_this_symbol` / `send_this_offset` | global that holds the object the send function is called on |
| `send_args` | `this_text` or `text` |

offsets are relative to the library base. for thumb functions add 1 to the offset. you can find
them by opening the client's `libsamp.so` in ida or ghidra and following the string references for
chat and commands. until both functions are set, the mod stays idle and logs a hint to `sampx.log`.

### game structs

the mobile game doesn't use the pc struct layouts. `CBaseModelInfo` keeps the model name
(`char[21]`) after the hash key, and `CEntity`'s flags are 64 bits wide:

| field | armeabi-v7a | arm64-v8a |
|-------|-------------|-----------|
| model info refs / txd / flags / col / lod / rw object | 0x1E / 0x20 / 0x28 / 0x2C / 0x30 / 0x34 | 0x22 / 0x24 / 0x2C / 0x30 / 0x38 / 0x40 |
| `CWeaponModelInfo` size | 0x40 | 0x58 |
| entity matrix / placement / rw object / model index | 0x14 / 0x04 / 0x18 / 0x26 | 0x18 / 0x08 / 0x20 / 0x32 |

on start the mod reads the model info offsets again from `CBaseModelInfo::AddRef`,
`CClumpModelInfo::SetClump` and `CBaseModelInfo::SetColModel` (thumb or arm64 code) and logs them
as `model info layout: ...`. it
checks the entity model index on the live vehicle pool (`entity model offset 0x.. confirmed`).
`[gta] entity_model_offset` forces it; 0 (the default) means automatic. the old `entity_model` key
held the pc offset and is ignored now.

`gVehicleAudioSettings` is static in the game, so it's found through the address
`CAEVehicleAudioEntity::GetVehicleAudioSettings` builds, then checked against known vehicles. the
stock engine sound is muted through it.

mobile texture lookups go to the game's texture databases before the current dictionary, and
vehicles only look there. while a custom dff is read, the mod installs its own texture find callback
that answers from the custom txd first.

vehicle dffs carry their collision. the game's collision plugin gives it to the model info that
`CCollisionPlugin::SetModelInfo` named, and the game only sets that while it loads a vehicle itself,
so reading a dff outside of that writes through a null pointer. the mod points the plugin at a
stand-in model info for each read. a replaced vehicle gets the new dff's collision, or keeps the
original one when the dff has none (`DeleteRwObject` would free it otherwise, and a vehicle without
a collision model crashes). the plugin copies the collision into a 64 KB scratch buffer, so a dff
with a bigger one is refused.

`[debug] dump_libs = 1` copies `libGTASA.so` and the sa-mp client library next to `sampx.log` (on a
background thread, once) for offline analysis.

### troubleshooting

check `sampx.log` in the game's android data folder, or logcat with the `SAMPX` tag.

| log | cause |
|-----|-------|
| no log at all | aml didn't load the mod. check the `mods` folder and that the build matches the game (armeabi-v7a or arm64-v8a) |
| `libGTASA.so not found` | not gta sa android |
| `libGTASA: missing ...` | different libGTASA version, that symbol needs adjusting |
| `entity model offset unclear` | vehicles aren't recognised, so variants and engine sounds stay off. send `sampx.log`, or set `[gta] entity_model_offset` |
| `gVehicleAudioSettings not found` | custom engine sounds play, but the stock engine stays audible |
| `chat/send addresses are not configured` | most common one. the bridge addresses for your sa-mp client aren't set |
| `samp bridge ready` but no `session active` | wrong addresses or `chat_args` / `send_args`, or the server runs an old `sampx.inc` |
| `connect to ... failed` | server method: game port not open for tcp or sampx_http not loaded. http method: host not reachable over plain http |
| `download x (0 bytes, http 404) failed` | the file isn't in the asset folder of the server that answers the asset url (`sampx_assets` of the running server, or the http host). upload it there |
| `download x cut short` / `the file is incomplete ... removed from the cache` | the transfer stopped early (network, timeout). it's downloaded again on the next try or connect |
| `texture dictionary could not be read (...)` | the txd is complete but the game didn't accept it. the line names the biggest texture; smaller or dxt-compressed textures load more reliably |
| `its collision is N bytes, the game reads at most 65536` | the dff's embedded collision is too big for the game's scratch buffer. shrink it |

### building

needs the android ndk (r21+), cmake and an androidmodloader checkout.

```
cmake -S android -B android/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-21 -DAML_DIR=<path to AndroidModLoader>
cmake --build android/build
```

copy `libsampx.so` into aml's `mods` folder. the log is written to `sampx.log` in the game's
android data folder and to logcat with the `SAMPX` tag.

for arm64 use `-DANDROID_ABI=arm64-v8a`. things to verify first on a device: the `model info layout`
and `entity model offset` lines in `sampx.log`, the timecyc array types, and the `CreateFxSystem`
signature.

## resamp (al loader)

ReSAMP (`com.alyn.resamp`, 64-bit) runs scripts through AL Loader instead of AML, so it gets its own
build of the android code: `libsampx_resamp.so`, plus a lua loader, `android/resamp/sampx.lua`. the
split follows how lua mods for ReSAMP are done: the lua side copies the `.so` to internal storage
(`ffi.load` refuses `/sdcard`), loads it with `ffi`, and every frame hands it what the native code can't
reach in ReSAMP:

- samp state and the local player id (`sampGetGamestate`, `sampGetPlayerIdByCharHandle`)
- exact samp id to game entity tables for streamed vehicles and players (`getAllVehicles`,
  `sampGetVehicleIdByCarHandle`, `getAllChars`); pointers are resolved natively from the script
  handles through `CPools`, and these ids win over the server's position hints
- the chat channel: `#SX:` lines are taken out in `samp.events` `onServerMessage` (or the raw
  ClientMessage rpc when `samp.events` is missing) and `/sx` commands go out through `sampSendChat`

the client still says `android` in `hello`, so the server include and `sampx_http` don't change.
inside the `.so`, `resa_platform.cpp` replaces aml (`dl_iterate_phdr`/`dlsym` with an own elf symbol
lookup, a small arm64 inline hook in `resa_hook.cpp`, a plain ini reader) and `resa_bridge.cpp`
replaces the `libsamp.so` chat hook. audio is bass only (aml's audio fallback isn't there).

install:

```
Android/data/com.alyn.resamp/files/mods/AL Loader/scripts/sampx.lua
Android/data/com.alyn.resamp/files/mods/AL Loader/lib/libsampx_resamp.so
Android/data/com.alyn.resamp/files/mods/AL Loader/sampx.ini        (optional, same keys as sampx.ini.example)
```

the log and `sampx_cache` go to `Android/data/com.alyn.resamp/files`. build it (no aml checkout
needed, arm64-v8a only):

```
cmake -S android -B android/build-resamp -G Ninja -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DSAMPX_RESAMP=ON -DCMAKE_BUILD_TYPE=Release
cmake --build android/build-resamp
```

## limitations

- pc: gta sa 1.0 us executable only. android: gta sa 2.00 / 2.10 `libGTASA.so` (armeabi-v7a and arm64-v8a).
- global carrier replacements affect every entity using that id on clients with the plugin, so pick
  ids your server doesn't use.
- 0.3.dl supports native skins and objects, vehicles still go through carriers.

## credits

- [plugin-sdk](https://github.com/DK22Pac/plugin-sdk) by dk22pac
- [samp-api](https://github.com/BlastHackNet/SAMP-API) by blasthack
- [safetyhook](https://github.com/cursey/safetyhook) by cursey
- [bass](https://www.un4seen.com/) by un4seen
- [pawn.raknet](https://github.com/katursis/Pawn.RakNet) by katursis
- [androidmodloader](https://github.com/RusJJ/AndroidModLoader) by rusjj

the mods shown in the video (lamborghini huracan, ferrari f40, mari rose, m4a1 twd by n4speed, and
the mount chiliad basecamp by red county mta) belong to their authors. they are not part of this
repository and are not covered by its license.

## license

mit, see [LICENSE](LICENSE).
