# The Vita installer

`SheepDogWolfVitaInstaller.exe` (Windows 10 or 11) makes the Vita's data folder, `ux0:data/sheepdogwolf`, from **your
own** copies of the game. It contains no game data, and nothing you give it leaves your PC.

| You give it | You get |
|---|---|
| **The PC game** (needed): the PC CD's image (`.cue`/`.bin`/`.iso`), the CD drive, or a folder with the game | the game's data (`Levels`, `Musics`, `Voices`, `References`, `Bonus`), the intro and credits movies converted to MP4, `environment.txt` with the default settings, and the Brazilian voice file's name fixed |
| *Sheep, Dog 'n' Wolf*, **PlayStation, Europe** (optional) | French, German and Dutch language packs with their own voices (`Languages`), and the sharper letters (`Font`) |
| *Sheep Raider*, **PlayStation, USA** (optional) | the mod `AcmeTraining`: the PlayStation hub's ACME training box (`Mods`) |
| **The downloaded `SheepD3D.vpk`** (optional) | your own `SheepD3D.vpk`: trophy pictures from the game's bonus gallery (`Bonus/*.sdw`, framed in the trophy's colour, as `tools/sdw_trophies_art.py` makes them) and the desert arch (`Decor.sdw` picture 4) as the LiveArea background. Install it **instead of** the download and **before the game's first start**: the trophy pictures are set up then and can't be changed later |

1. Start the program, choose your PC game, and the PlayStation discs if you have them.
2. Press **Make**. It takes a minute or two (FFmpeg, about 200 MB, is downloaded once for the movies, from
   [BtbN/FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds)).
3. Copy the `sheepdogwolf` folder it made into `ux0:data/` on the Vita, and install `SheepD3D.vpk` with VitaShell
   (the one it made, if you gave it the download; see the READ ME it writes).

Pressing Make again on the same folder only does what is missing. The folder holds your game's files: don't share it.

Without a window: `SheepDogWolfVitaInstaller.exe --pc <PC CD image or folder> --out <folder> [--pal <PS1 Europe image>]
[--usa <PS1 USA image>] [--no-movies] [--no-languages] [--no-font] [--no-acme] [--ffmpeg <ffmpeg.exe>]`.

## Building it

`vita\installer\build_installer.ps1` (Python 3 with `pip install pyinstaller pillow`) packs `sdw_installer.py`,
`cdimage.py`, the font and two tools of this repository, `langtool.exe` (`tools/langtool.cpp`) and
`psxdav_convert.exe` (`tools/psxdav_convert.cpp`), from the PC build's `build\Release`, into
`build\installer\SheepDogWolfVitaInstaller.exe`. `python vita/installer/sdw_installer.py` runs the same without
building (`--tools <folder>` points it at the two tools).

How each part is made: the CD images are read directly (ISO 9660 with Joliet names, 2048- or 2352-byte sectors);
the movies (`Levels/Demos/*.BVS`, Indeo 5) become H.264 Main 3.1 + AAC 48 kHz; the language packs come from
`langtool install` and `langtool export` (channels 4 and 5 of the PS1 Europe disc are German and Dutch), with the
PS1 wheel pictures redrawn to the PC's 90-degree slices and the PS1 font enlarged 4 times with Scale2x; the ACME box is
the PS1 USA hub's `SCENE.WAR` with resources 301, 133 and 143 made importable, the box's points moved to its centre and
its collision box appended (see the wiki's Mods page, 10.8), and its `SCENE.DAV` converted by `psxdav_convert`.

The window's lettering is Lilita One by Juan Montoreano (SIL Open Font License, `fonts/`).
