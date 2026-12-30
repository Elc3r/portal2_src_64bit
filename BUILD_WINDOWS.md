# Portal 2 for Windows x64 (experimental)

This is a secondary, experimental Windows x64 port (see [README.md](README.md)
for the primary macOS port). It runs from a separate copy of your Steam game
data, using Direct3D 9, DirectSound and [FFmpeg](src/thirdparty/ffmpeg/README.md)
with XAudio2 for movie audio. The normal Steam launch button still starts the
original game.

## Before you start

- Install Portal 2 through Steam and keep Steam running when you play.
- Install Git for Windows with Git LFS and Python 3.12 or later. Make sure
  `git`, `git lfs` and `python` work in PowerShell. Use a Windows `tar.exe`
  with Zstandard support to extract GNU Make.
- Install Visual Studio 2019 Build Tools with **Desktop development with C++**,
  the MSVC v142 x64/x86 toolset and a Windows SDK. The tested SDK was
  10.0.26100.0.
- Supply `redistributable_bin\win64\steam_api64.dll` from Steamworks SDK
  **1.53a**. The build checks the DLL's architecture and exports and
  generates its import library. The game's 32-bit Steam API cannot be used.
- Choose a short, writable checkout path without spaces. Allow space for
  build outputs and a second copy of the game data (about 15 GiB total in
  testing, including ~12 GiB for the staged game copy).

## Clone and prepare the libraries

Run these commands in PowerShell. If you already cloned the repository,
start at the repository root and skip the first two lines.

```powershell
git clone https://github.com/Elc3r/portal2-64bit.git
Set-Location portal2-64bit
git -c core.autocrlf=false submodule update --init -- src/lib
git -C src/lib lfs pull --include=".gitattributes"
git -C src/lib lfs pull --include="common/x64/dx11sdk/*"
```

Initialize `src/lib` **before** running either setup or build scripts.
The pinned submodule stores its own `.gitattributes` as an LFS pointer.
Git may print `is not a valid attribute name` during checkout. The first
pull restores that file, then the second fetches the x64 DirectX libraries.
The line-ending setting applies only to the submodule update command.

Check that the two libraries below contain binary data. At the pinned revision
their sizes are 5,092 and 83,152 bytes respectively. If either is a small
text pointer, resolve the LFS download before building.

```powershell
Get-Item src/lib/common/x64/dx11sdk/d3d9.lib, src/lib/common/x64/dx11sdk/d3dx9.lib |
    Select-Object Name, Length
```

## Build Release x64

Stay at the repository root. Replace the example Steamworks path with your
local DLL. Run each step after the previous one succeeds.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File src/devtools/setup_steam_api_win64.ps1 -SteamApi "C:\steamworks_sdk\redistributable_bin\win64\steam_api64.dll"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File src/devtools/build_portal2_win64.ps1
```

The first build downloads and verifies FFmpeg 6.1.6 and GNU Make. It builds
the five FFmpeg DLLs with MSVC before generating the Visual Studio projects.
The build finishes with `Built client.` after 58 targets. Look in
`src/build/win64/ffmpeg.log` or `src/build/win64/<target>.log` for errors.
Generated libraries can make `git status` report changes inside `src/lib`.

## Stage and launch

Close the game. The staging script locates Portal 2 through Steam and copies
the data into `src/build/win64/portal2_runtime/`. It excludes the original
`portal2/bin` and `portal2/SAVE` directories and adds the new x64 binaries.
Keep this directory separate from the Steam installation.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File src/devtools/stage_portal2_win64.ps1
```

If detection fails, append `-SteamDir "C:\Program Files (x86)\Steam\steamapps\common\Portal 2"`
to that command, using your own installation path. Start Steam, then launch
the staged executable from the repository root.

```powershell
& .\src\build\win64\portal2_runtime\portal2_win64.exe -game portal2 -windowed -w 1280 -h 720
```

To check a campaign map directly, append `+map sp_a1_intro3`. Omit `-novid`,
`-dev` and `-console` to see the startup movie. If Windows reports a missing
`d3dx9_41.dll`, install Microsoft's [DirectX End-User Runtimes (June 2010)](https://www.microsoft.com/en-us/download/details.aspx?id=8109).

After a code change, close the game, rerun the build command and refresh
the binaries in the existing copy. Repeat the full staging step if the
Steam game data has changed.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File src/devtools/stage_portal2_win64.ps1 -BinariesOnly
```

## Known limitations

- TrackIR and the embedded HTML window are disabled.
- The reconstructed PuzzleMaker library is included in the Win64 target list.
  Its build, Windows Imaging Component decoder and runtime still need a Windows test.
- The image utilities lack PNG import/export and the legacy DXT/ATI texture
  encoders. Existing compressed game textures still render.
- Windows tests cover selected campaign maps, portal traversal, video playback
  and a save loaded after restarting the game. A full campaign playthrough
  and compatibility with saves from the original client remain unverified.
- Two local x64 clients stayed connected across a scripted co-op map change.
  Steam invitations, play with the official client, split-screen, controller
  support and Workshop downloads need further testing.
- Only a subset of targets has been tested in Debug.

The [Windows development log](docs/BUILD_WINDOWS_X64.md) records the test
scenarios and older milestones. The local smoke tests mentioned there are
excluded from the repository.
