# PROJECTKNOWLEDGE.md — Living Architectural Blueprint

> **Living Document Rule:** Update this file whenever new modules, `#SX:` protocol commands, `SX_*` Pawn APIs, memory hooks, config keys, or build targets are added or modified.

---

## 1. Project Overview & Tech Stack

**sampx** (`sampx-plugins`) is a runtime asset-streaming and modding framework for **SA-MP 0.3.7-R1**, **SA-MP 0.3.DL-R1**, and **GTA SA Android (AML, experimental)**. Servers stream custom skins, vehicles (global & per-vehicle variants), weapon models/skins, objects, collisions, animations (`.ifp`), audio (`.wav`/`.mp3`/`.ogg`), `timecyc.dat`, particle FX, post-FX, camera shake, and a native 2D UI layer to clients with `sampx.asi` / `libsampx.so` installed, while vanilla clients fall back seamlessly.

- **PC Client (`client/`):** C++23, CMake 3.20+, MSVC (`Win32` / x86, Release-only, `/MT`), `plugin-sdk` (GTA SA 1.0 US + RenderWare + BASS), `SAMP-API` (fetched via CMake `FetchContent`), `SafetyHook` + `Zydis`, `WinINet`. Output: `sampx.asi`.
- **Android Client (`android/`):** C++17, CMake 3.20+, Android NDK r21+ (`armeabi-v7a` / `arm64-v8a`, Ninja), `AndroidModLoader` (AML, `libsampx.so`) or ReSAMP AL Loader (`SAMPX_RESAMP=ON`, `libsampx_resamp.so` + `android/resamp/sampx.lua`), POSIX sockets / `dlopen`/`dlsym`.
- **open.mp Server Component (`server/omp/`):** C++17, CMake 3.20+, `open.mp-sdk` + `pawn` AMX + `pawn-natives` (auto-detected locally in `references/` or fetched via `FetchContent`), Winsock2 / POSIX sockets. Output: `sampx.dll` / `sampx.so` (x86). Replaces `Pawn.RakNet` + `sampx_http` on open.mp servers while preserving `#SX:` / `/sx` wire protocol parity.
- **Legacy HTTP Asset Server Plugin (`server/sampx_http/`):** C++17, Winsock2 (`ws2_32.lib` on Windows) / POSIX sockets (`-m32 -lpthread` on Linux). Output: `sampx_http.dll` / `sampx_http.so`.
- **Server Scripting (`pawn/` & `examples/`):** Pawn (`sampx.inc` dual-mode: native bindings under `_INC_open_mp` / `SAMPX_OMP`, legacy `Pawn.RakNet` stock implementation otherwise).
- **CI/CD (`.github/workflows/ci-release.yml`, `.github/workflows/ci-android.yml`):** Automated builds for `sampx.dll` (x86), `sampx.so` (x86 on `ubuntu:20.04`), and `sampx.asi` (32-bit PC) with sequential SemVer tagging & GitHub Releases (`ci-release.yml`), plus standalone Android Client CI (`ci-android.yml`) for AML (`armeabi-v7a`, `arm64-v8a`) and ReSAMP (`arm64-v8a`).
- **Tooling (`tools/`):** Python 3 (`sampx_make_assets.py`) for generating sample `.wav` audio and `tc_crimson.dat`.

---

## 2. Repository Map

```text
sampx-plugins/
├── client/                  # PC ASI plugin (sampx.asi)
│   ├── CMakeLists.txt       # Win32-only C++23 build; fetches SAMP-API, links Plugin + wininet
│   └── src/
│       ├── main.cpp         # Entry (SampX ctor), GameProcess/Render2dStuff SafetyHooks, Tick() loop
│       ├── samp_bridge.*    # SA-MP version detection (0.3.7-R1 / 0.3.DL-R1), chat & vehicle-create hooks
│       ├── samp_r1.cpp      # 0.3.7-R1 pool/chat/command/cursor bridge via SAMP-API
│       ├── samp_dl.cpp      # 0.3.DL-R1 pool/chat/command/cursor/native-model bridge via SAMP-API
│       ├── protocol.*       # #SX: framing, /sx outbox queue, hello/ack handshake, command dispatch
│       ├── downloader.*     # WinINet async asset fetcher into sampx_cache/<version>_<name> + WhenReady
│       ├── models.*         # Custom ped/vehicle/object/weapon/mapping/optional models & .col loading
│       ├── variants.*       # Per-vehicle variants (SetupRender/ResetAfterRender) & per-player weapon skins
│       ├── vehicle_seats.*  # RHD/LHD ped_frontseat & driver/passenger entry/exit door hooks
│       ├── anim.*           # External .ifp loading into CAnimManager, ped & looping object animations
│       ├── bass_api.*       # Dynamic BASS audio DLL loader & function table
│       ├── sound.*          # 2D/3D/attached SFX, weapon gunshot overrides/swaps, RPM engine loops
│       ├── effects.*        # FxManager world/attached particle FX, post-FX flags, camera shake
│       ├── timecyc.*        # Global and per-player timecyc.dat overrides
│       ├── ui.*             # Native 1080p-dp CSprite2d/CFont UI (panel/text/sprite/button/bar, tweens, clicks)
│       ├── window.*         # Window/input state helpers for cursor & click handling
│       └── util.*           # String/arg parsing, IsSafeName, HasAllowedExtension, CacheDir, logging
├── android/                 # Experimental AML / ReSAMP mod (libsampx.so / libsampx_resamp.so)
│   ├── CMakeLists.txt       # Android NDK C++17 build (AML_DIR or SAMPX_RESAMP=ON)
│   ├── sampx.ini.example    # Config template for libsamp.so chat/send offsets/symbols
│   ├── resamp/
│   │   └── sampx.lua        # AL Loader Lua bridge for ReSAMP (arm64-v8a)
│   └── src/
│       ├── main.cpp         # OnModLoad(), libGTASA.so GameProcess hook, Tick()
│       ├── aml.*            # AML interface wrapper (Hook, log, config)
│       ├── gta.*            # Runtime dlsym resolution of libGTASA.so symbols & model info offsets
│       ├── samp_bridge.*    # Configurable libsamp.so chat/send-command hook bridge (via sampx.ini)
│       ├── resa*            # ReSAMP platform, inline hook, bridge, and FFI entrypoints
│       ├── protocol.*       # #SX: / /sx protocol (android caps subset)
│       ├── downloader.*     # HTTP-only asset downloader (no HTTPS)
│       ├── models.*         # Global skin/vehicle/weapon/object replacement
│       ├── variants.*       # Per-vehicle variants & per-player weapon skins (Android)
│       ├── vehicle_seats.*  # RHD/LHD ped_frontseat & driver/passenger entry/exit door hooks (Android 32/64-bit)
│       ├── sound.*          # BASS / AML audio playback, weapon & engine sound swaps (Android)
│       ├── entities.*       # Pool-to-SA-MP entity matching from server me|/ent| hints
│       ├── timecyc.*        # Timecyc override
│       ├── effects.*        # World/attached particle FX, post-FX flags, camera shake
│       └── util.*           # Android logging (sampx.log + logcat SAMPX) & parsing
├── server/
│   ├── omp/                 # Native open.mp component (sampx.dll / sampx.so)
│   │   ├── CMakeLists.txt   # Cross-platform C++17 build (local refs or FetchContent)
│   │   └── src/
│   │       ├── main.cpp     # COMPONENT_ENTRY_POINT()
│   │       ├── component.*  # SampXComponent (IComponent, config.json, events, stream/tick hints, Pawn callbacks)
│   │       ├── protocol.*   # SessionManager, #SX: chunking, /sx parser, SyncPlayer, Android entity hints, state store
│   │       ├── http_server.*# Embedded HTTP/1.1 static asset server (WinSock2 / POSIX)
│   │       ├── natives.*    # 59 PAWN_NATIVE SX_* bindings
│   │       └── version.hpp.in
│   └── sampx_http/          # Legacy SA-MP plugin serving assets on game TCP port
│       ├── sampx_http.cpp   # Multi-threaded TCP HTTP/1.1 GET/HEAD static file server
│       ├── sampx_http.def   # Windows DLL exports
│       ├── build.bat        # Windows MSVC x86 build script
│       └── build_linux.sh   # Linux g++ -m32 build script
├── pawn/
│   └── sampx.inc            # Dual-mode Pawn API (native under open.mp; Pawn.RakNet stocks on SA-MP)
├── .github/workflows/
│   ├── ci-release.yml       # Auto-versioned CI/CD for sampx.dll, sampx.so, and sampx.asi
│   └── ci-android.yml       # Standalone Android client CI for AML (32/64-bit) and ReSAMP
├── examples/
│   └── sxtest.pwn           # Comprehensive demo filterscript (/sxmenu)
├── docs/
│   └── protocol.md          # Wire protocol specification (#SX: / /sx command table & UI properties)
├── tools/
│   └── sampx_make_assets.py # Generates sample WAVs and crimson timecyc.dat
└── references/              # Local external SDKs & reference implementations (do not scan blindly)
    ├── AndroidModLoader/
    ├── omp-cef/
    ├── open.mp-sdk/
    ├── plugin-sdk/
    └── SAMP-API/
```

---

## 3. Core Architecture & Data Flow

1. **Initialization & Frame Loop (`client/src/main.cpp`):**
   - `SampX` constructor initializes `sx::window::Init()`, installs `SafetyHookInline` on `GameProcess` (`0x53BEE0`) and `Render2dStuff` (`0x53E230`), and registers `Events::d3dResetEvent` / `Events::shutdownRwEvent`.
   - First `Tick()` initializes `anim`, `models`, `timecyc`, `sound`, `effects`, `ui`, `dl`, `variants`, registers `variants::BeforeVehicleCreate`/`AfterVehicleCreate` with `samp_bridge`, and installs sound hooks.
   - `sx::samp::Init(&sx::net::FilterChat)` polls until `samp.dll` is loaded and chat is ready, detects `037R1` or `03DL`, and hooks `CChat::AddMessage` + `CVehiclePool` creation.
   - Every frame: `net::Process()` -> `dl::Process()` -> `models::Process()` -> `variants::Process()` -> `effects::Process()` -> `sound::Process()` -> `ui::Process()`. UI renders in `HookedRender2dStuff()`.
2. **Wire Protocol & Handshake (`docs/protocol.md`, `client/src/protocol.cpp`, `pawn/sampx.inc`):**
   - **Server → Client:** `SendClientMessage` lines prefixed with `#SX:>` (continuation) or `#SX:.` (final), pipe-delimited (`|`). Intercepted in `CChat::AddMessage` (`FilterChat`) so they never appear in chat.
   - **Client → Server:** `/sx <payload>` (max 127 chars, 120ms outbox rate limit) intercepted by `Pawn.RakNet` on RPC `50` (`SX_RPC_SERVER_COMMAND`) before `OnPlayerCommandText`.
   - **Handshake:** On connect, client sends `hello|1|<ver>|<caps>` up to 15 times every 2s until server responds with `ack|1|<assetUrl>`.
3. **Asset Streaming (`client/src/downloader.cpp`, `server/sampx_http/sampx_http.cpp`):**
   - Server sends `file|<name>|<version>|<size>`. Client checks `sampx_cache/<version>_<name>` and downloads missing/mismatched files via WinINet (PC) or HTTP sockets (Android). Subsystems register via `sx::dl::WhenReady(files, callback)`.
   - `sampx_http` reads `server.cfg` (port fallback) and `plugins/sampx_http.cfg` (`port`, `dir`, `max_connections`, `max_per_ip`, `enabled`), binding TCP on the game port.
4. **Per-Entity Variants (`client/src/variants.cpp`):**
   - Vehicle variants swap model data around `CVehicle::SetupRender` (`0x6D64F0`) and `ResetAfterRender` (`0x6D0E20`).
   - Weapon skins hook `CPed::AddWeaponModel` (`0x5E5ED0`) per ped.
5. **Vehicle Seat & Door Side (`client/src/vehicle_seats.cpp`, `android/src/vehicle_seats.cpp`):**
   - Auto-detects RHD vehicles when `ped_frontseat.x < -0.05f` (normalizing stored dummy X to `+abs(x)`) or via server `vdrive|<m|v>|<target>|<0|1|2>` (`SX_SetVehicleDriveSide` / `SX_SetVehicleVariantDriveSide` / `SX_SetCustomVehicleDriveSide`).
   - Swaps variant `CVehicleModelInfo` state around `CPed::SetPedPositionInCar` (`0x5DF910`), `CCarEnterExit::*` (`0x64E740`, `0x64E550`, `0x6504C0`, `0x64F110`, `0x64F190`, `0x64F1E0`, `0x64F070`, `0x650BB0`, `0x6528F0`), and `CTaskComplexEnterCar::*` (`0x63AB70`, `0x63E040`), mirroring front doors (`8 <-> 10`) and seat X for RHD automobiles.

---

## 4. Critical Invariants & Existing Features (Do-Not-Break List)

- **PC Build Architecture:** `client/CMakeLists.txt` **must** be built as 32-bit (`-A Win32`) **Release** only. Debug builds alter `SAMP-API` struct layouts and crash.
- **GTA SA Target:** PC targets **GTA SA 1.0 US** (`PLUGIN_SGV_10US`) with hardcoded addresses (`0x53BEE0`, `0x53E230`, `0x6D64F0`, `0x6D0E20`, `0x5E5ED0`). Android targets 32-bit `armeabi-v7a` `libGTASA.so`.
- **SA-MP Detection:** `samp_bridge.cpp` identifies `samp.dll` via PE `AddressOfEntryPoint` (`kEntryR1 = 0x31DF13`, `kEntryDL = 0xFDB60`).
- **Protocol Framing & Fast-Path:** `#SX:` frame buffer is capped at `kMaxFrame = 4096` bytes. `vset|` commands are dispatched immediately inside `FilterChat` when `g_active` is true rather than queued to `g_inbox`.
- **Asset Security:** Client `IsSafeName` (<=64 chars, `[a-zA-Z0-9_-.]`, no leading `.`) and `HasAllowedExtension` (`.dff .txd .col .ifp .dat .wav .mp3 .ogg`). `sampx_http` only serves `GET`/`HEAD` on plain files inside `g_cfg.dir`, blocking path traversal and hidden files.
- **Pawn Include Order & Limits:** `Pawn.RakNet` must be included before `sampx.inc`. Default static limits (`SX_MAX_FILES=256`, `SX_MAX_MODELS=128`, `SX_MAX_SOUNDS=64`, `SX_MAX_VARIANTS=64`, `SX_MAX_WEAPON_SKINS=16`, `SX_MAX_IFP=32`) are overridable via `#define` before `#include <sampx>`.

---

## 5. Build, Test & Verification Commands

- **PC Client (`sampx.asi`):**
  ```powershell
  cmake -S client -B client/build -A Win32 -DPLUGIN_SDK_DIR=<path-to-plugin-sdk>
  cmake --build client/build --config Release
  ```
- **open.mp Server Component (`sampx.dll` / `sampx.so`):**
  - Windows (x86):
    ```powershell
    cmake -S server/omp -B server/omp/build -A Win32
    cmake --build server/omp/build --config Release
    ```
  - Linux (x86):
    ```bash
    cmake -S server/omp -B server/omp/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32 -DCMAKE_SHARED_LINKER_FLAGS=-m32
    cmake --build server/omp/build
    ```
- **HTTP Server Plugin (`sampx_http.dll` / `sampx_http.so`):**
  - Windows: `server\sampx_http\build.bat` (VS 2022 Build Tools x86)
  - Linux: `server/sampx_http/build_linux.sh` (`g++ -m32`)
- **Android Client (`libsampx.so`):**
  ```powershell
  cmake -S android -B android/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-21 -DAML_DIR=<path-to-AndroidModLoader>
  cmake --build android/build
  ```
- **Asset Generator:** `python tools/sampx_make_assets.py <out_dir> <gta_dir>`
- **Knowledge Graph Refresh (Graphify, Python 3.13):**
  Run AST extraction excluding `references/` into `graphify-out/` whenever files or symbols are added/removed.

---

## 6. Local Reference Directory Index (`references/`)

Consult these local reference repositories before modifying or extending domain-specific code:

| Reference Folder | Technical Contents | When Agent Must Consult |
| :--- | :--- | :--- |
| `references/plugin-sdk/` | GTA SA 1.0 US class definitions (`plugin_sa/game_sa/`), RenderWare types (`rw/`), BASS audio headers (`shared/bass/`), `SafetyHook` + `Zydis` (`safetyhook/`). | Adding/modifying GTA SA hooks, `CModelInfo`/`CVehicle`/`CPed`/`CAnimManager`/`FxManager`/`CSprite2d`/`CFont` calls, or `SafetyHook` usage in `client/`. |
| `references/SAMP-API/` | SA-MP 0.3.7-R1 and 0.3.DL-R1 client memory layouts (`CChat`, `CNetGame`, `CVehiclePool`, `CPlayerPool`, `CGame`). | Modifying `client/src/samp_bridge.*`, `samp_r1.cpp`, `samp_dl.cpp`, or adding new SA-MP client hooks/pool lookups. |
| `references/AndroidModLoader/` | AML mod headers (`mod/amlmod.h`, `mod/config.h`, `mod/logger.h`), `ARMPatch`, and NDK build patterns. | Modifying `android/src/aml.*`, `android/CMakeLists.txt`, or ARM thumb/hook logic in `android/`. |
| `references/open.mp-sdk/` | Official open.mp C++ SDK (`include/`, `lib/`). | Porting or extending server-side plugins (`server/`) to native open.mp components or checking open.mp server/RakNet/RPC interfaces. |
| `references/omp-cef/` | Reference open.mp/SA-MP client-server plugin architecture (`src/`, `cmake/`, `vcpkg.json`). | Designing complex client-server synchronization, RakNet/RPC patterns, or modern C++/CMake plugin structures. |
