cmake_minimum_required(VERSION 3.22)

project(BoringAudioPlayer VERSION 1.4.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(POLICY CMP0077)
    cmake_policy(SET CMP0077 NEW)
endif()
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

include(FetchContent)

# Build TagLib 2.3.2 statically (FLAC, MP3, MP4/ALAC/AAC, Opus, OGG, MKA/WebM, WAV, AIFF, APE, WavPack)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_BINDINGS OFF CACHE BOOL "" FORCE)
set(WITH_ZLIB OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    taglib
    URL https://github.com/taglib/taglib/releases/download/v2.3.2/taglib-2.3.2.tar.gz
    URL_HASH SHA256=3ca2d8afaa7f1cf7f6ed10e511ebc368bfacd6dcaa3dbfa690b89e502e8963dc
)
FetchContent_MakeAvailable(taglib)

# Path to libmpv headers (contains mpv/client.h)
set(MPV_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/mpv/include" CACHE PATH "Path to libmpv include directory")
if(NOT EXISTS "${MPV_INCLUDE_DIR}/mpv/client.h")
    message(FATAL_ERROR "Could not find mpv/client.h in MPV_INCLUDE_DIR='${MPV_INCLUDE_DIR}'. Pass -DMPV_INCLUDE_DIR=<path>.")
endif()

# Embedded fonts prepared by CI (or downloaded automatically on local configure)
set(EMBEDDED_FONT_DIR "${CMAKE_SOURCE_DIR}/third_party/fonts" CACHE PATH "Directory containing RobotoMono.ttf and GoogleSansFlex.ttf")

if(NOT EXISTS "${EMBEDDED_FONT_DIR}/RobotoMono.ttf")
    file(MAKE_DIRECTORY "${EMBEDDED_FONT_DIR}")
    message(STATUS "Downloading Roboto Mono variable font (OFL)...")
    file(DOWNLOAD
        "https://github.com/google/fonts/raw/refs/heads/main/ofl/robotomono/RobotoMono%5Bwght%5D.ttf"
        "${EMBEDDED_FONT_DIR}/RobotoMono.ttf"
        STATUS _RM_STATUS
    )
    list(GET _RM_STATUS 0 _RM_CODE)
    if(NOT _RM_CODE EQUAL 0)
        message(FATAL_ERROR "Failed to download RobotoMono.ttf: ${_RM_STATUS}")
    endif()
endif()

if(NOT EXISTS "${EMBEDDED_FONT_DIR}/GoogleSansFlex.ttf")
    file(MAKE_DIRECTORY "${EMBEDDED_FONT_DIR}")
    message(STATUS "Downloading Google Sans Flex variable font (OFL)...")
    file(DOWNLOAD
        "https://github.com/google/fonts/raw/refs/heads/main/ofl/googlesansflex/GoogleSansFlex%5BROND,opsz,slnt,wdth,wght%5D.ttf"
        "${EMBEDDED_FONT_DIR}/GoogleSansFlex.ttf"
        STATUS _GSF_STATUS
    )
    list(GET _GSF_STATUS 0 _GSF_CODE)
    if(NOT _GSF_CODE EQUAL 0)
        message(FATAL_ERROR "Failed to download GoogleSansFlex.ttf: ${_GSF_STATUS}")
    endif()
endif()

set_source_files_properties(assets/app.rc PROPERTIES
    INCLUDE_DIRECTORIES "${EMBEDDED_FONT_DIR}"
)

add_executable(BoringAudioPlayer WIN32
    src/main.cpp
    src/audio_engine.h
    src/audio_engine.cpp
    src/metadata.h
    src/metadata.cpp
    src/renderer.h
    src/renderer.cpp
    src/window.h
    src/window.cpp
    src/smtc.h
    src/smtc.cpp
    src/registry.h
    src/registry.cpp
    assets/app.rc
    assets/app.manifest
)

target_include_directories(BoringAudioPlayer PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${MPV_INCLUDE_DIR}"
    "${EMBEDDED_FONT_DIR}"
    "${taglib_SOURCE_DIR}/taglib"
    "${taglib_SOURCE_DIR}/taglib/toolkit"
    "${taglib_SOURCE_DIR}/taglib/flac"
    "${taglib_SOURCE_DIR}/taglib/mp4"
    "${taglib_SOURCE_DIR}/taglib/riff"
    "${taglib_SOURCE_DIR}/taglib/riff/wav"
    "${taglib_SOURCE_DIR}/taglib/riff/aiff"
    "${taglib_SOURCE_DIR}/taglib/wavpack"
    "${taglib_SOURCE_DIR}/taglib/ape"
)

target_compile_definitions(BoringAudioPlayer PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    TAGLIB_STATIC
)

if(MSVC)
    target_compile_options(BoringAudioPlayer PRIVATE
        /utf-8
        /EHsc
        /W3
        /Zc:__cplusplus
        /bigobj
    )
endif()

target_link_libraries(BoringAudioPlayer PRIVATE
    tag
    d2d1
    dwrite
    d3d11
    dxgi
    dcomp
    dwmapi
    windowscodecs
    shell32
    ole32
    comdlg32
    shlwapi
    shcore
    windowsapp
    runtimeobject
)
