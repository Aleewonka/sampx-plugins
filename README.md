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
server/sampx_http/ optional server plugin, serves assets over tcp on the game port
pawn/sampx.inc     pawn api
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

sampx_http: `build.bat` on windows (vs 2022 build tools), `build_linux.sh` on linux (g++-multilib).

## android (aml)

`android/` is an experimental port that builds `libsampx.so` as an
[androidmodloader](https://github.com/RusJJ/AndroidModLoader) mod. it speaks the same protocol, so
the server side doesn't change. android clients identify as `SX_CLIENT_ANDROID`.

status: written against the exported `libGTASA.so` symbols, not tested on a device yet.

supported on android right now:

- asset download over `http://`. an `https://` asset url is retried as `http://`, so the host has
  to answer without ssl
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

### troubleshooting

check `sampx.log` in the game's android data folder, or logcat with the `SAMPX` tag.

| log | cause |
|-----|-------|
| no log at all | aml didn't load the mod. check the `mods` folder and that it's an armeabi-v7a build |
| `libGTASA.so not found` | not the 32-bit gta sa android build |
| `libGTASA: missing ...` | different libGTASA version, that symbol needs adjusting |
| `chat/send addresses are not configured` | most common one. the bridge addresses for your sa-mp client aren't set |
| `samp bridge ready` but no `session active` | wrong addresses or `chat_args` / `send_args`, or the server runs an old `sampx.inc` |
| `connect to ... failed` | server method: game port not open for tcp or sampx_http not loaded. http method: host not reachable over plain http |

### building

needs the android ndk (r21+), cmake and an androidmodloader checkout.

```
cmake -S android -B android/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-21 -DAML_DIR=<path to AndroidModLoader>
cmake --build android/build
```

copy `libsampx.so` into aml's `mods` folder. the log is written to `sampx.log` in the game's
android data folder and to logcat with the `SAMPX` tag.

things to verify first on a device: the model info field offsets in `android/src/gta.h` (taken
from the 32-bit pc layout), the timecyc array types, and the `CreateFxSystem` signature.

## limitations

- pc: gta sa 1.0 us executable only. android: 32-bit (armeabi-v7a) `libGTASA.so` only.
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
