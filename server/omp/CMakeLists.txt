cmake_minimum_required(VERSION 3.20)
project(sampx_omp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "Minimum policy version for legacy subprojects")

set(SAMPX_VERSION_MAJOR 1 CACHE STRING "Major version")
set(SAMPX_VERSION_MINOR 0 CACHE STRING "Minor version")
set(SAMPX_VERSION_PATCH 0 CACHE STRING "Patch version")
set(SAMPX_VERSION_PRERELEASE 0 CACHE STRING "Pre-release number")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/version.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp"
    @ONLY
)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

# Prefer local checkouts if available; otherwise fetch pinned commits for CI builds.
set(DEFAULT_OMP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../references/open.mp-sdk")
if(NOT DEFINED OMP_SDK_DIR AND EXISTS "${DEFAULT_OMP_SDK_DIR}/CMakeLists.txt")
    set(OMP_SDK_DIR "${DEFAULT_OMP_SDK_DIR}")
endif()

if(DEFINED OMP_SDK_DIR AND EXISTS "${OMP_SDK_DIR}/CMakeLists.txt")
    add_subdirectory("${OMP_SDK_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps_omp_sdk")
else()
    FetchContent_Declare(
        omp_sdk
        GIT_REPOSITORY https://github.com/openmultiplayer/open.mp-sdk.git
        GIT_TAG 08cc69a32d96c0eb8fe063d26c78259e54ca853f
        GIT_SUBMODULES_RECURSE TRUE
    )
    FetchContent_MakeAvailable(omp_sdk)
    set(OMP_SDK_DIR "${omp_sdk_SOURCE_DIR}")
endif()

if(DEFINED PAWN_AMX_DIR AND EXISTS "${PAWN_AMX_DIR}/source/amx/amx.h")
    set(_PAWN_AMX_DIR "${PAWN_AMX_DIR}")
else()
    FetchContent_Declare(
        pawn_amx
        GIT_REPOSITORY https://github.com/openmultiplayer/compiler.git
        GIT_TAG bca794a1bc17c6bcb60c1fd0360b4daaff63d50a
        SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/deps/pawn"
    )
    FetchContent_GetProperties(pawn_amx)
    if(NOT pawn_amx_POPULATED)
        FetchContent_Populate(pawn_amx)
    endif()
    set(_PAWN_AMX_DIR "${pawn_amx_SOURCE_DIR}")
endif()

if(DEFINED PAWN_NATIVES_DIR AND EXISTS "${PAWN_NATIVES_DIR}/NativeFunc.hpp")
    set(_PAWN_NATIVES_DIR "${PAWN_NATIVES_DIR}")
    get_filename_component(_PAWN_NATIVES_PARENT "${_PAWN_NATIVES_DIR}" DIRECTORY)
else()
    FetchContent_Declare(
        pawn_natives
        GIT_REPOSITORY https://github.com/Y-Less/pawn-natives.git
        GIT_TAG 4607563bc393e14d499a73a8cfb7d4f226130a45
        SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/deps/pawn-natives"
    )
    FetchContent_GetProperties(pawn_natives)
    if(NOT pawn_natives_POPULATED)
        FetchContent_Populate(pawn_natives)
    endif()
    set(_PAWN_NATIVES_DIR "${pawn_natives_SOURCE_DIR}")
    set(_PAWN_NATIVES_PARENT "${CMAKE_CURRENT_BINARY_DIR}/deps")
endif()

add_library(sampx_omp MODULE
    src/main.cpp
    src/component.cpp
    src/protocol.cpp
    src/http_server.cpp
    src/natives.cpp
)

set_target_properties(sampx_omp PROPERTIES
    OUTPUT_NAME "sampx"
    PREFIX ""
)

target_include_directories(sampx_omp PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${_PAWN_NATIVES_PARENT}"
    "${_PAWN_NATIVES_DIR}"
    "${_PAWN_AMX_DIR}/source"
)

if(UNIX)
    target_include_directories(sampx_omp PRIVATE "${_PAWN_AMX_DIR}/source/linux")
endif()

target_link_libraries(sampx_omp PRIVATE OMP-SDK)

if(WIN32)
    target_compile_definitions(sampx_omp PRIVATE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
    )
    target_link_libraries(sampx_omp PRIVATE ws2_32)
endif()

if(MSVC)
    target_compile_options(sampx_omp PRIVATE /MP /permissive- /Zc:__cplusplus /W3)
else()
    target_compile_definitions(sampx_omp PRIVATE HAVE_STDINT_H=1)
    set_target_properties(sampx_omp PROPERTIES CXX_VISIBILITY_PRESET hidden)
    target_compile_options(sampx_omp PRIVATE -Wall -Wextra -Wno-unused-parameter)
    find_package(Threads REQUIRED)
    target_link_libraries(sampx_omp PRIVATE Threads::Threads)
endif()
