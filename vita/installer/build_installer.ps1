# Sheep, Dog 'n' Wolf for PS Vita - makes the installer program: build\installer\SheepDogWolfVitaInstaller.exe
# (one file, Python inside).
#   & vita\installer\build_installer.ps1 [-Tools <folder with langtool.exe and psxdav_convert.exe>]
#                                     (PowerShell, from the repository; needs Python 3 with PyInstaller and Pillow:
#                                      python -m pip install --user pyinstaller pillow)
# The two tools are this repository's own (tools/langtool.cpp, tools/psxdav_convert.cpp; the PC build makes them in
# build\Release). The program holds only this project's code, Pillow and one open font: no game data. It is meant for
# the Releases page beside SheepD3D.vpk.
param([string]$Tools = "")
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
if (-not $Tools) { $Tools = "$repo\build\Release" }
$out = "$repo\build\installer"
New-Item -ItemType Directory -Force "$out\bin" | Out-Null
foreach ($t in 'langtool.exe', 'psxdav_convert.exe') {
    if (-not (Test-Path "$Tools\$t")) { throw "$t not found in $Tools (build the PC version first: cmake --build build --config Release --target langtool psxdav_convert)" }
    Copy-Item "$Tools\$t" "$out\bin\$t" -Force
}
# (the builder's folders, e.g. C:\Users\<name>\..., out of the tools' copies: nothing of this PC in the program)
python "$repo\vita\installer\scrub_paths.py" $env:USERNAME "$out\bin\langtool.exe" "$out\bin\psxdav_convert.exe"
if ($LASTEXITCODE) { throw "the tools still hold this PC's user name: not packed" }
$sep = ';'
$ErrorActionPreference = 'Continue'   # (PyInstaller writes its progress to stderr; its exit code decides)
python -m PyInstaller --noconfirm --clean --onefile --windowed `
  --name SheepDogWolfVitaInstaller `
  --distpath "$out" --workpath "$out\work" --specpath "$out" `
  --paths "$repo\vita\installer" --paths "$repo\tools" --hidden-import cdimage `
  --hidden-import sdw_trophies --hidden-import sdw_trophies_art --hidden-import vita_livearea `
  --exclude-module PIL.ImageQt --exclude-module PIL.ImageTk --exclude-module numpy --exclude-module matplotlib `
  --add-data "$repo\vita\installer\fonts${sep}fonts" `
  --add-binary "$out\bin\langtool.exe${sep}bin" `
  --add-binary "$out\bin\psxdav_convert.exe${sep}bin" `
  "$repo\vita\installer\sdw_installer.py"
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($code) { throw "PyInstaller failed ($code)" }
Get-Item "$out\SheepDogWolfVitaInstaller.exe" | Select-Object Name, Length, LastWriteTime
