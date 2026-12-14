cmake_minimum_required(VERSION 3.20)
project(sampx_android LANGUAGES CXX)

if(NOT ANDROID)
    message(FATAL_ERROR "build with the android ndk toolchain file")
endif()

option(SAMPX_RESAMP "build the ReSAMP (AL Loader) variant" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SAMPX_COMMON_SOURCES
    src/util.cpp
    src/gta.cpp
    src/protocol.cpp
    src/downloader.cpp
    src/models.cpp
    src/timecyc.cpp
    src/effects.cpp
    src/entities.cpp
    src/sound.cpp
    src/variants.cpp
    src/vehicle_seats.cpp
)

if(SAMPX_RESAMP)
    if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
        message(FATAL_ERROR "the ReSAMP build is arm64-v8a only")
    endif()

    add_library(sampx_resamp SHARED
        ${SAMPX_COMMON_SOURCES}
        src/resa_main.cpp
        src/resa_platform.cpp
        src/resa_bridge.cpp
        src/resa_hook.cpp
    )
    target_include_directories(sampx_resamp PRIVATE src)
    target_compile_definitions(sampx_resamp PRIVATE SAMPX_RESAMP=1)
    target_compile_options(sampx_resamp PRIVATE -O2 -fexceptions -frtti -Wall -Wno-unused-function -fvisibility=hidden)
    target_link_options(sampx_resamp PRIVATE -Wl,--exclude-libs,ALL)
    target_link_libraries(sampx_resamp PRIVATE log dl)
    return()
endif()

if(NOT DEFINED AML_DIR)
    set(AML_DIR "$ENV{AML_DIR}")
endif()
if(NOT EXISTS "${AML_DIR}/mod/amlmod.h")
    message(FATAL_ERROR "set AML_DIR to an AndroidModLoader checkout (folder that contains mod/amlmod.h)")
endif()

set(SAMPX_SOURCES
    ${SAMPX_COMMON_SOURCES}
    src/main.cpp
    src/aml.cpp
    src/samp_bridge.cpp
)

foreach(extra mod/config.cpp mod/logger.cpp)
    if(EXISTS "${AML_DIR}/${extra}")
        list(APPEND SAMPX_SOURCES "${AML_DIR}/${extra}")
    endif()
endforeach()

add_library(sampx SHARED ${SAMPX_SOURCES})
target_include_directories(sampx PRIVATE src "${AML_DIR}")
target_compile_options(sampx PRIVATE -O2 -fexceptions -frtti -Wall -Wno-unused-function)
target_link_libraries(sampx PRIVATE log dl)
