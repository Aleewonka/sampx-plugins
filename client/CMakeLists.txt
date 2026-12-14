cmake_minimum_required(VERSION 3.20)
project(sampx LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "sampx must be built as 32-bit (use -A Win32)")
endif()

if(NOT DEFINED PLUGIN_SDK_DIR)
    set(PLUGIN_SDK_DIR "$ENV{PLUGIN_SDK_DIR}")
endif()
if(NOT EXISTS "${PLUGIN_SDK_DIR}/plugin_sa/plugin_sa.h")
    message(FATAL_ERROR "Set PLUGIN_SDK_DIR to a built plugin-sdk checkout")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

include(FetchContent)
FetchContent_Declare(sampapi
    GIT_REPOSITORY https://github.com/BlastHackNet/SAMP-API.git
    GIT_TAG 6d4db99ab41f19d1a6a7c6cd48f5878bd1e14b62)
FetchContent_MakeAvailable(sampapi)
set_property(TARGET sampapi PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")

add_library(sampx SHARED
    src/main.cpp
    src/util.cpp
    src/samp_bridge.cpp
    src/samp_r1.cpp
    src/samp_dl.cpp
    src/protocol.cpp
    src/downloader.cpp
    src/models.cpp
    src/variants.cpp
    src/vehicle_seats.cpp
    src/window.cpp
    src/timecyc.cpp
    src/bass_api.cpp
    src/sound.cpp
    src/effects.cpp
    src/anim.cpp
    src/ui.cpp
    ${PLUGIN_SDK_DIR}/safetyhook/safetyhook.cpp
    ${PLUGIN_SDK_DIR}/safetyhook/Zydis.c
)

set_target_properties(sampx PROPERTIES SUFFIX ".asi" OUTPUT_NAME "sampx")

target_include_directories(sampx PRIVATE
    src
    ${PLUGIN_SDK_DIR}/plugin_sa
    ${PLUGIN_SDK_DIR}/plugin_sa/game_sa
    ${PLUGIN_SDK_DIR}/plugin_sa/game_sa/enums
    ${PLUGIN_SDK_DIR}/plugin_sa/game_sa/rw
    ${PLUGIN_SDK_DIR}/shared
    ${PLUGIN_SDK_DIR}/shared/game
    ${PLUGIN_SDK_DIR}/safetyhook
)

target_compile_definitions(sampx PRIVATE
    GTASA PLUGIN_SGV_10US RW
    _CRT_SECURE_NO_WARNINGS _CRT_NON_CONFORMING_SWPRINTFS
    _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
    NOMINMAX WIN32_LEAN_AND_MEAN
    _MBCS
)

target_compile_options(sampx PRIVATE /MP /permissive- /Zc:__cplusplus /W3)

target_link_directories(sampx PRIVATE
    ${PLUGIN_SDK_DIR}/output/lib
    ${PLUGIN_SDK_DIR}/shared/bass
)

target_link_libraries(sampx PRIVATE Plugin sampapi wininet)
