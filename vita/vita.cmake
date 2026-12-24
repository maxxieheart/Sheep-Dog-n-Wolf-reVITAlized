# The PS Vita build: SheepD3D as a .vpk, with VitaSDK, vitaGL (OpenGL ES through the Vita's GXM), SDL2 and libpng.
# Included by CMakeLists.txt when the toolchain is VitaSDK's:
#
#   cmake -S . -B build-vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
#   cmake --build build-vita
#
# (or vita/build.sh). Needs the VitaSDK packages sdl2, libpng, zlib and vitaGL (vdpm installs its own dependencies:
# vitaShaRK, libmathneon, SceShaccCgExt, taihen). The output is build-vita/SheepD3D.vpk; see vita/README.md for the
# memory card's files.
#
# Based on the Nintendo Switch port's switch/switch.cmake: no launcher (the options come from environment.txt and the
# in-game pause menu), the OpenGL ES renderer (src/render/gl/) instead of SDL3's GPU API, the platform layer in
# src/platform/vita/ and the SDL2 audio, .wav and Win32 pieces in src/platform/sdl2/.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED OFF)
set(CMAKE_CXX_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_TITLEID "SDWR00001") # four letters and five digits: the Vita's id for the installed game
set(VITA_APP_NAME "Sheep, Dog 'n' Wolf reVITAlized") # the name under the bubble
set(VITA_VERSION "01.30") # version 1.3

message(STATUS "SheepD3D: PS Vita/${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")

# ---------------------------------------------------------------------------
# The level objects' property layouts: in the tree (src/include/scenaric_props.h), as for the other builds
# ---------------------------------------------------------------------------

if(NOT EXISTS "${CMAKE_SOURCE_DIR}/src/include/scenaric_props.h")
    message(FATAL_ERROR "src/include/scenaric_props.h is missing: configure a desktop build once to generate it")
endif()

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------

file(GLOB GAME_SRC CONFIGURE_DEPENDS
        src/app/*.cpp
        src/engine/*.cpp
        src/engine/mods/*.cpp
        src/engine/mods/*.c
        src/fx/*.cpp
        src/game/*.cpp
        src/objects/*.cpp
        )

file(GLOB JPEG_SRC CONFIGURE_DEPENDS
        src/jpeg/*.c
        )

add_library(ijg STATIC ${JPEG_SRC})
target_compile_options(ijg PRIVATE -w -O2)

add_executable(SheepD3D
        ${GAME_SRC}
        src/compat/pure_slots.cpp
        src/render/render_select.cpp
        src/render/perf_overlay.cpp
        src/render/gl/gl_render_device.cpp
        src/render/gl/gl_host_vita.cpp
        src/platform/save_store.c
        src/platform/options.c
        src/platform/crt_posix_compat.cpp
        src/platform/dsound_sdl.cpp           # DirectSound over Platform_Voice* (no SDL calls of its own)
        src/platform/sdl2/platform_audio_sdl2.cpp
        src/platform/sdl2/wav_sdl2.cpp
        src/platform/sdl2/win32_sdl2_compat.cpp
        src/platform/vita/platform_vita.cpp
        src/platform/vita/movie_vita.cpp
        src/platform/vita/trophy_vita.cpp     # the trophies (sceNpTrophy, with the NoTrpDrm plugin)
        )

target_include_directories(SheepD3D PRIVATE
        src/include
        )

set(SDW_VERSION "dev" CACHE STRING "the version the game shows")
target_compile_definitions(SheepD3D PRIVATE
        SDW_RENDER_GL
        SDW_VERSION="${SDW_VERSION}"
        )

# ---------------------------------------------------------------------------
# Compiler options (as the Switch build's: see switch/switch.cmake in the Switch port for the reasons)
# ---------------------------------------------------------------------------

# -fsigned-char: the game code expects a signed char, which ARM does not default to
# -fno-strict-aliasing: decompiled code reads the same memory through several types
# -fkeep-inline-functions: helpers inline in the files that define them are also linked from other files
target_compile_options(SheepD3D PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
        $<$<COMPILE_LANGUAGE:CXX>:-fpermissive>
        $<$<COMPILE_LANGUAGE:CXX>:-fkeep-inline-functions>
        -fsigned-char
        -fno-strict-aliasing
        -ffunction-sections
        -fdata-sections
        -mcpu=cortex-a9
        -mfpu=neon
        -w
        $<$<CONFIG:Release>:-O2>
        )

target_link_options(SheepD3D PRIVATE -Wl,--gc-sections)
# vita-elf-create appends the module's SCE tables after the code (segment 0). The SDK's linker script (armvita.x)
# starts the data at the next 64 KiB boundary, so the free room there depends on the code's size by chance: with
# other SDK/vitaGL versions it was too small ("Cannot allocate ... bytes for SCE data at end of segment 0; segment 1
# overlaps"). __sce_headroom, read by that script, always leaves at least 64 KiB more (address space only).
target_link_options(SheepD3D PRIVATE -Wl,--defsym=__sce_headroom=0x10000)

# ---------------------------------------------------------------------------
# Libraries: vitaGL and what it needs, SDL2 (audio, threads, the log) and the system modules it uses, libpng
# ---------------------------------------------------------------------------

target_link_libraries(SheepD3D PRIVATE
        ijg
        vitaGL
        vitashark
        SceShaccCgExt
        mathneon
        taihen_stub
        SceShaccCg_stub
        SceKernelDmacMgr_stub
        SDL2
        png16
        z
        SceGxm_stub
        SceDisplay_stub
        SceCtrl_stub
        SceNpTrophy_stub_weak
        SceAppMgr_stub
        SceAppUtil_stub
        SceAvPlayer_stub
        SceAudio_stub
        SceAudioIn_stub
        SceSysmodule_stub
        SceIofilemgr_stub
        SceCommonDialog_stub
        SceTouch_stub
        SceHid_stub
        SceMotion_stub
        ScePower_stub
        SceProcessmgr_stub
        m
        stdc++
        pthread
        )

# ---------------------------------------------------------------------------
# The .vpk: eboot.bin, the LiveArea's icon (vita/sce_sys/icon0.png, 128 x 128) and the bubble's name
# ---------------------------------------------------------------------------

# The bubble's icon must be a 128 x 128 PNG with a 256-colour palette (8-bit indexed), or the home screen shows it
# white. vita/local/icon0.png, made from your own copy of the game and never committed (.gitignore), is used when it
# is there; else the project's icon.
if(EXISTS "${CMAKE_SOURCE_DIR}/vita/local/icon0.png")
    set(VITA_ICON "${CMAKE_SOURCE_DIR}/vita/local/icon0.png")
else()
    set(VITA_ICON "${CMAKE_SOURCE_DIR}/vita/sce_sys/icon0.png")
endif()

# The LiveArea (the screen after tapping the bubble): vita/sce_sys/livearea/contents/template.xml with a background
# (bg.png) and a start picture (startup.png). From vita/local/livearea/ (made from your own copy of the game, never
# committed) when they are there; else the public build's own, vita/sce_sys/livearea/contents/ (no game art, drawn by
# tools/vita_livearea.py).
set(VITA_LIVEAREA_DIR "${CMAKE_SOURCE_DIR}/vita/local/livearea")
if(NOT (EXISTS "${VITA_LIVEAREA_DIR}/bg.png" AND EXISTS "${VITA_LIVEAREA_DIR}/startup.png"))
    set(VITA_LIVEAREA_DIR "${CMAKE_SOURCE_DIR}/vita/sce_sys/livearea/contents")
endif()
set(VITA_LIVEAREA_FILES
        FILE ${CMAKE_SOURCE_DIR}/vita/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
        FILE ${VITA_LIVEAREA_DIR}/bg.png sce_sys/livearea/contents/bg.png
        FILE ${VITA_LIVEAREA_DIR}/startup.png sce_sys/livearea/contents/startup.png)

# the trophy pack: tools/sdw_trophies.py draws badges (published); vita/local/trophy/TROPHY.TRP, made by
# tools/sdw_trophies_art.py from your own copy of the game's bonus artwork and never committed, is used when it is there
set(VITA_TROPHY_TRP "${CMAKE_SOURCE_DIR}/vita/sce_sys/trophy/NPWR97471_00/TROPHY.TRP")
if(EXISTS "${CMAKE_SOURCE_DIR}/vita/local/trophy/TROPHY.TRP")
    set(VITA_TROPHY_TRP "${CMAKE_SOURCE_DIR}/vita/local/trophy/TROPHY.TRP")
endif()

vita_create_self(eboot.bin SheepD3D UNSAFE) # UNSAFE: the clock settings (scePowerSet*ClockFrequency)
vita_create_vpk(SheepD3D.vpk ${VITA_TITLEID} eboot.bin
        VERSION ${VITA_VERSION}
        NAME ${VITA_APP_NAME}
        FILE ${VITA_ICON} sce_sys/icon0.png
        ${VITA_LIVEAREA_FILES}
        # the trophy pack, taken with the NoTrpDrm plugin
        FILE ${VITA_TROPHY_TRP} sce_sys/trophy/NPWR97471_00/TROPHY.TRP
        )
