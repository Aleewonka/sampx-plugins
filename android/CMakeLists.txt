cmake_minimum_required(VERSION 3.20)
project(sampx_android LANGUAGES CXX)

if(NOT ANDROID)
    message(FATAL_ERROR "build with the android ndk toolchain file")
endif()

if(NOT DEFINED AML_DIR)
    set(AML_DIR "$ENV{AML_DIR}")
endif()
if(NOT EXISTS "${AML_DIR}/mod/amlmod.h")
    message(FATAL_ERROR "set AML_DIR to an AndroidModLoader checkout (folder that contains mod/amlmod.h)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SAMPX_SOURCES
    src/main.cpp
    src/aml.cpp
    src/util.cpp
    src/gta.cpp
    src/samp_bridge.cpp
    src/protocol.cpp
    src/downloader.cpp
    src/models.cpp
    src/timecyc.cpp
    src/effects.cpp
    src/entities.cpp
    src/sound.cpp
    src/variants.cpp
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
