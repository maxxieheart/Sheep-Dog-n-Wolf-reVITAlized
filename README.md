# Sheep, Dog 'n' Wolf reVITAlized

**Sheep, Dog 'n' Wolf reVITAlized** is an unofficial, non-commercial port of *Sheep, Dog 'n' Wolf* (*Sheep Raider*, 1999), the PC game, to the **PS Vita**.
It is **[Rewooled](https://github.com/SDW-Community/Sheep-Dog-n-Wolf-Rewooled)**, the SDW-Community's open-source
rebuild of the PC game, made to run natively on the Vita: with the OpenGL renderer of the Nintendo Switch port, its own
platform layer, the game's movies on the Vita's video decoder, and support for sdw-decomp's data mods. It runs every
level at 60 frames per second, and adds trophies, a level selector and language packs.

> **No game data is in this repository.** You need your own, legally owned copy of the PC game. The port reads all
> levels, pictures, sounds, music and movies from your copy's files. Please don't ask for game files or open issues
> about where to get them.

The full history of Rewooled is kept in this repository. Rewooled's own README is in
[docs/README-Rewooled.md](docs/README-Rewooled.md).

## Download

A ready-made `SheepD3D.vpk` is on the [Releases page](../../releases). It holds only the port's own program, its own
bubble and LiveArea pictures (lu9's knife-and-fork icon and a field with sheep, no game art) and a trophy pack with
its own badges: still no game data. You need your own copy of the PC game, copied to the Vita as the wiki's
[Installing on the Vita](../../wiki/Installing-on-the-Vita) describes. Installing a newer version over an older one
keeps your saves.

**The easy way: the installer.** `SheepDogWolfVitaInstaller.exe` (Windows 10 or 11) makes the whole folder for the
Vita from **your own** copies of the game, with nothing to install or build:

1. Start it and choose your **PC game**: the PC CD's image (`.cue`/`.bin`/`.iso`), the CD drive, or a folder with
   the game (needed). If you have them, also choose *Sheep, Dog 'n' Wolf* for the **PlayStation, Europe** (French,
   German and Dutch with their own voices, and sharper letters) and *Sheep Raider* for the **PlayStation, USA**
   (the ACME training box mod), and the downloaded **`SheepD3D.vpk`** (it makes your own copy, with trophy and
   LiveArea pictures from your game: install that one instead, before the game's first start, and keep it to
   yourself).
2. Press **Make**. It takes a minute or two; for the movies it downloads FFmpeg once (about 200 MB).
3. Copy the `sheepdogwolf` folder it made into `ux0:data/` on the Vita, and install `SheepD3D.vpk` with VitaShell.

The installer checks that your PC game is the right version, reads CD images directly, and keeps everything on your
PC: the folder it makes holds your own game's files, so don't share it. Its source is in `vita/installer/`
(`python vita/installer/sdw_installer.py` runs the same with Python).

**By hand**, without the installer: the wiki's [Installing on the Vita](../../wiki/Installing-on-the-Vita).

## What you need

- A PS Vita or PS TV that runs homebrew (HENkaku / Ensō), with VitaShell.
- **Your own copy of the PC game** (*Sheep, Dog 'n' Wolf*, PAL PC version; others may work but were not tested).
- The shader compiler `ur0:data/libshacccg.suprx`, which vitaGL needs: extract it from your own Vita with
  [ShaRKF00D](https://github.com/Rinnegatamante/ShaRKF00D).
- About 520 MB free on the memory card.
- Optional: [FFmpeg](https://ffmpeg.org/) on the PC for the movies, and the
  [NoTrpDrm](https://github.com/Rinnegatamante/NoTrpDrm) plugin for the trophies.

## Installing, settings and mods

Everything is in the **[wiki](../../wiki)**:

- [Installing on the Vita](../../wiki/Installing-on-the-Vita): the `.vpk`, your game files, the movies, `libshacccg.suprx`
- [Settings](../../wiki/Settings): `environment.txt`, Screen Percent, the level selector, languages
- [Trophies](../../wiki/Trophies): the 20 trophies and the NoTrpDrm plugin
- [Mods](../../wiki/Mods): data mods, the Start → MODS page, the level editor
- [Building from source](../../wiki/Building-from-source): VitaSDK, vdpm, Vita3K
- [Troubleshooting](../../wiki/Troubleshooting): `log.txt`, crash reports, the freeze detector
- [Credits](../../wiki/Credits)

## Status

The game runs on a real Vita (firmware 3.60) at 60 frames per second at the default settings. Every level (the
tutorial, Levels 1-14, the bonus levels B1 and B2, Planet X), the hub, the movies (intro and credits), saving,
sleep and resume, the trophies, the language packs and the data mods were checked on it.

Known problems and gaps:

- **Screen Percent above 100** costs speed (125: 55-60, 150: 30-40, 200: 19-30 frames per second), and a new value is
  used from the next start.
- **Data mods**: `sound <id> from <Level>` and the inventory pictures of items brought from other levels are not
  supported yet. **Code mods** (`.dll`) cannot run on the Vita.
- **French, German and Dutch voices** need your own PlayStation PAL disc; the PC game has only their texts.
- The **ACME training box** from the PlayStation hub is a data mod that the installer makes from your own
  PlayStation USA disc.
- Only the **PAL PC version** was tested.

## Reporting a problem

Please open an issue on GitHub with:

- what happened and where: the level, and what you were doing;
- `ux0:data/sheepdogwolf/log.txt`, and `log-previous.txt` if the game crashed;
- `freeze.txt` if there is one, and after a crash the newest `ux0:data/psp2core-*.psp2dmp`;
- a photo or screenshot if something looks wrong;
- your firmware version, your `environment.txt`, and which mods and plugins you use.

Never attach game files (levels, voices, music, movies, `SheepD3D.exe`, disc images): they belong to the game's
rights holders.

## Project layout

| Path | What it is |
|---|---|
| `src/` | Rewooled: the game's program, rebuilt as C and C++ |
| `src/platform/vita/` | the Vita's platform layer: buttons, settings, clocks, the log, the freeze detector, the movies |
| `src/render/gl/` | the OpenGL ES renderer from the Switch port, with its Vita host (vitaGL) |
| `src/engine/mods/` | data mod support (sdw-decomp's level patcher and its connection to Rewooled) |
| `src/engine/trophies.cpp`, `src/platform/vita/trophy_vita.cpp` | the trophies |
| `vita/` | the Vita build (`vita.cmake`), the bubble icon, the LiveArea, the trophy pack, the crash report tool |
| `tools/sdw_trophies.py`, `tools/vita_livearea.py` | the trophy pack and the LiveArea pictures (no game art) |
| `vita/installer/` | the installer that makes the Vita's folder from your own copies of the game |
| `tools/langtool.cpp`, `tools/font_hd.py`, `tools/sdw_trophies_art.py` | language packs, a sharper font and a trophy pack with game art, made from your own copy |

## Credits

This port stands on the work of many people. Thank you all.

**The game this port runs**
- **[Sheep, Dog 'n' Wolf: Rewooled](https://github.com/SDW-Community/Sheep-Dog-n-Wolf-Rewooled)** by the
  SDW-Community and the Rewooled decompilation contributors (MIT): the decompiled game, the whole of `src/` that is
  not named below. The decompilation was done with Claude and Codex coordinating via an MCP mailbox server; in-game
  testing and knowledge of the game's inner workings came from the Sheep Raider community.
- **[sdw_re_stuff](https://github.com/uhwot/sdw_re_stuff)** by uhwot (MIT): the research into the game's asset formats
  (WAR, DAV, SND and others) that Rewooled builds on.
- **lu9**: the project's icon (`res/icon.png`), also the Vita's bubble (`vita/sce_sys/icon0.png`) and its LiveArea
  start button.
- **The whole Sheep Raider Discord community**, for helping crack this game open.

**The Nintendo Switch port**
- **[SheepDogWolf-NX](https://github.com/adumah/SheepDogWolf-NX)** by adumah (MIT): the OpenGL ES 3 renderer
  (`src/render/gl/gl_render_device.cpp`) and the build without a launcher (`switch/switch.cmake`), the starting point of the Vita's
  (`vita/vita.cmake`).

**Mods**
- **[sdw-decomp](https://github.com/SDW-Community/sdw-decomp)** by the SDW-Community (MIT): the data mod format and its
  level patcher (`src/engine/mods/levelpatch.c`, `.h`, with `LICENSE-sdw-decomp.txt`), the 3D level editor and
  `make_model.py` that make the mods, and the example mods Crate and Windmill.

**Vita homebrew**
- **[VitaSDK](https://vitasdk.org/)** by the VitaSDK team: the compilers and libraries for the Vita.
- **[vitaGL](https://github.com/Rinnegatamante/vitaGL)** by Rinnegatamante (LGPL): OpenGL on the Vita (with its
  vitaShaRK and math-neon parts).
- **[SDL2](https://www.libsdl.org/)** by the SDL team and the Vita port's maintainers (zlib licence): sound and
  threads on the Vita (`src/platform/sdl2/`).
- **[NoTrpDrm](https://github.com/Rinnegatamante/NoTrpDrm)** by Rinnegatamante: lets the Vita take the port's own
  unsigned trophy pack.
- **Vita TRP Builder** by withLogic: the trophy pack format that `tools/sdw_trophies.py` writes.
- **[ShaRKF00D](https://github.com/Rinnegatamante/ShaRKF00D)** by Rinnegatamante: extracts the shader compiler vitaGL
  needs from your own Vita.
- **[VitaShell](https://github.com/TheOfficialFloW/VitaShell)** by TheFloW, and HENkaku / Ensō: installing and running
  homebrew.
- **[Vita3K](https://vita3k.org/)**: the Vita emulator used for testing on the PC.

**Libraries and tools**
- **The Independent JPEG Group's JPEG library**, release 6 (IJG licence, `src/jpeg/`). This software is based in part
  on the work of the Independent JPEG Group.
- **The OpenGL ES headers** by the Khronos Group (MIT, `src/render/gl/khronos/`).
- **[libpng](http://www.libpng.org/)** and **[zlib](https://zlib.net/)**: linked into the Vita build.
- **[SDL3](https://www.libsdl.org/)** (zlib licence) and **[Dear ImGui](https://github.com/ocornut/imgui)** (MIT):
  downloaded by Rewooled's PC build.
- **[FFmpeg](https://ffmpeg.org/)**: converts the game's movies for the Vita. The installer downloads it from
  [BtbN's FFmpeg builds](https://github.com/BtbN/FFmpeg-Builds) (GPL) when it is needed.
- **[Lilita One](https://fonts.google.com/specimen/Lilita+One)** by Juan Montoreano (SIL Open Font License): the
  installer's lettering (`vita/installer/fonts/`).
- **[PyInstaller](https://pyinstaller.org/)**: makes the installer one program.
- **[MSYS2](https://www.msys2.org/)**, **[CMake](https://cmake.org/)**, **Python** with **Pillow**: the build and the
  tools.

The Vita port itself (the platform layer, the vitaGL host, the movie player, the crash fixes and the mod support) was
made with Claude (Anthropic).

## Licence

The project's own code is released under the **MIT licence**, as Rewooled's (see [LICENSE](LICENSE) and
[NOTICE.md](NOTICE.md)). Parts that come from others keep their own licences
([docs/third-party.md](docs/third-party.md)). The licence covers only the code in this repository. It gives no rights
to the game, its data or its trademarks.

## Disclaimer

This is a fan project made for preservation and study. It is not affiliated with, endorsed by or sponsored by
Infogrames, Atari, Warner Bros., the SDW-Community or Sony. All trademarks belong to their owners. No game data or
copyrighted assets are distributed here; you must supply your own legally owned copy of the game.
