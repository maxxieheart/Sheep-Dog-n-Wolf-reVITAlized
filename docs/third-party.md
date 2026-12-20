# What comes from others

## Sheep, Dog 'n' Wolf: Rewooled (SDW-Community)

https://github.com/SDW-Community/Sheep-Dog-n-Wolf-Rewooled - the decompiled game: everything in `src/` not named
below, the PC builds and the tools. Its full history is kept in this repository. MIT License, "Copyright (c) 2026
Sheep, Dog 'n' Wolf decompilation contributors" ([LICENSE](../LICENSE)); [NOTICE.md](../NOTICE.md) says what that
licence does and does not cover.

## SheepDogWolf-NX (adumah)

https://github.com/adumah/SheepDogWolf-NX - the Nintendo Switch port: the OpenGL ES 3 renderer `src/render/gl/gl_render_device.cpp`
(with this port's changes for vitaGL; `gl_api.*`, `gl_host.h` and the PC and Vita hosts `gl_host_sdl3.cpp` and
`gl_host_vita.cpp` are this port's own) and its build `switch/switch.cmake`, which `vita/vita.cmake` is based on. MIT License, the same terms and holder as
Rewooled's.

## sdw-decomp (SDW-Community)

https://github.com/SDW-Community/sdw-decomp - the data mod format and its level patcher: `src/engine/mods/levelpatch.c`
and `levelpatch.h`, from sdw-decomp's `mods/loader/levelpatch.c` (commit 677cc76), with a few small changes for
Rewooled (the base offsets of files imported into the level's block, `_snprintf`). MIT License, "Copyright (c) 2026 Sheep, Dog 'n' Wolf
decompilation contributors" ([src/engine/mods/LICENSE-sdw-decomp.txt](../src/engine/mods/LICENSE-sdw-decomp.txt)).
`mods.cpp`, `mods.h` and the tables `mod_*.inc` (made by `tools/mod_*.py` from this repository's own source) are this
port's own.

## The Independent JPEG Group's JPEG library

`src/jpeg/`, release 6, unmodified except for `README-SDW.md` and `jconfig.h`. Under the IJG's own terms, stated in
[src/jpeg/README](../src/jpeg/README). This software is based in part on the work of the Independent JPEG Group.

## The Khronos OpenGL ES headers

`src/render/gl/khronos/` (`GLES3/gl3.h`, `gl3platform.h`, `KHR/khrplatform.h`), Copyright The Khronos Group Inc., MIT
(stated in each file).

## The trophy pack's format (withLogic's Vita TRP Builder)

`tools/sdw_trophies.py` writes `vita/sce_sys/trophy/NPWR97471_00/TROPHY.TRP` as an unencrypted version-2 TRP, in the
layout of withLogic's Vita TRP Builder. The script and the badge pictures it draws are this port's own; the badges'
letters are drawn with the system's Arial Bold (or DejaVu Sans Bold) font. The pack needs Rinnegatamante's NoTrpDrm
plugin (https://github.com/Rinnegatamante/NoTrpDrm) on the Vita; nothing of the plugin is in this repository.

## The installer's font: Lilita One (Juan Montoreano)

`vita/installer/fonts/LilitaOne-Regular.ttf`, Copyright (c) 2011 Juan Montoreano, with Reserved Font Name Lilita,
under the SIL Open Font License 1.1 ([vita/installer/fonts/LilitaOne-OFL.txt](../vita/installer/fonts/LilitaOne-OFL.txt)).

## Used by the installer, not in this repository

- FFmpeg (GPL), downloaded by the installer from https://github.com/BtbN/FFmpeg-Builds when movies are wanted.
- PyInstaller, which packs the installer into one program.

## Linked into the Vita build, not in this repository

Installed with VitaSDK's `vdpm`, under their own licences:

- vitaGL, vitaShaRK, libmathneon (Rinnegatamante): LGPL / MIT, see https://github.com/Rinnegatamante/vitaGL
- SDL2 (zlib licence), libpng (libpng licence), zlib (zlib licence)
- VitaSDK's system stubs and newlib

A `.vpk` that is shared must be built without `vita/local/` (pictures made from the game).

## Downloaded by the PC build, not in this repository

SDL3 (zlib licence) and Dear ImGui (MIT), as Rewooled's [NOTICE.md](../NOTICE.md) says.
