# Linux x86-64 development build

The Linux target builds all 67 native x86-64 Portal 2 targets from source,
including the launcher, engine, matchmaking, client, server, vendored libpng
and supporting libraries. By default it builds with Steamworks SDK **1.53a**
(matching macOS and Windows x64), SDL2, ToGL, vendored Protobuf 2.3.0 and the
same FFmpeg movie decoder as macOS and Windows. An optional `--no-steam` mode
is available for headless/offline builds without Steamworks.

## Prerequisites

Use an x86-64 Linux checkout with no spaces in the path. The following
packages cover the build and headless test on Ubuntu 26.04.

```sh
sudo apt install build-essential clang python3 perl pkg-config uuid-dev zlib1g-dev \
    libsdl2-dev libgl-dev libegl1 libegl-mesa0 libgl1-mesa-dri \
    libfontconfig-dev libfreetype-dev libavformat-dev libavcodec-dev \
    libavutil-dev libswscale-dev libswresample-dev
```

The build uses GCC for VPC and Clang for Protobuf and the runtime. You can skip
the prebuilt libraries in the `src/lib` submodule. Supply
`redistributable_bin/linux64/libsteam_api.so` from Steamworks SDK **1.53a**
(or pass `--no-steam` to build without Steamworks).

## Build and test

Run from the repository root. Pass the 64-bit Linux Steamworks SDK 1.53a
`libsteam_api.so` on the first build:

```sh
python3 src/devtools/build_portal2_linux.py --steam-api /path/to/libsteam_api.so
```

Later builds automatically reuse `game/bin/libsteam_api.so` by default. To
build and run the headless smoke test without Steamworks:

```sh
python3 src/devtools/build_portal2_linux.py --no-steam --smoke-test
```

The script builds the vendored Protobuf 2.3.0 compiler (`protoc`) and static
runtime (`libprotobuf.a`), generates GNU Make projects for the `portal2_linux`
group and builds `game/portal2_linux`, the engine libraries in `game/bin/`,
`client.so`, `server.so` and `matchmaking.so` in `game/portal2/bin/` and stages
`game/portal2_linux.sh`. Use `-j 2` to limit parallel jobs, `--generate-only`
to stop after VPC, or omit all run flags to build without launching.

When launched via `game/portal2_linux.sh` in a desktop session with a
Steam-enabled build (`game/bin/libsteam_api.so` present), the script
automatically preloads Steam's 64-bit `steamrt64/gameoverlayrenderer.so`
(falling back to `ubuntu12_64/gameoverlayrenderer.so`), sets
`SteamAppId`/`SteamGameId`/`SteamOverlayGameId` to `620`, and defaults
`SDL_VIDEODRIVER=x11` when `DISPLAY` is set because Steam's OpenGL overlay
hooks GLX (X11/XWayland) rather than Wayland/EGL. Set
`PORTAL2_NO_STEAM_OVERLAY=1` to disable overlay injection (and keep native
Wayland), or `STEAM_OVERLAY_SO=/path/to/gameoverlayrenderer.so` to override
the library path.

The smoke test loads `engine.so` and `valve_avi.so`, initializes the local
filesystem, SDL/OpenGL, input, VPhysics and VScript, then shuts down.
It uses SDL's offscreen driver and requires working EGL and desktop OpenGL.
Mesa software rendering works on a VM without a desktop session.

## Run with local game data

Keep the original directory layout under `game/`. Copy the content directories
from your Portal 2 installation, including `portal2/`, `platform/`, `update/`,
the installed `portal2_dlc*` directories and any language packs. Leave out
platform binaries, launchers, saves and personal settings. Keep the VPK index
and all numbered chunks together. Git ignores local game data.

Verify the mounted search paths without starting gameplay:

```sh
python3 src/devtools/build_portal2_linux.py --check-content
```

This checks two four-byte file signatures through the engine filesystem:
`maps/sp_a1_intro1.bsp` (a loose map) and `materials/debug/blue4x4.vtf`
(a texture inside `pak01`).

Pass game arguments after `--run` to start Portal 2, or launch
`game/portal2_linux.sh` directly:

```sh
./game/portal2_linux.sh -windowed -w 800 -h 600 +map sp_a2_laser_intro
```

Both `build_portal2_linux.py --run` and `portal2_linux.sh` automatically select
offscreen video and dummy audio when neither `DISPLAY` nor `WAYLAND_DISPLAY` is
set. On a headless VM with software rendering, pass `+mat_autoload_glshaders 0`
to skip up-front shader preloading. Note that the first launch without
`-nosound` rebuilds `maps/soundcache/_master.cache` (~90 s once); subsequent
launches start in a few seconds.

For a quick headless startup and shutdown check (exit code `0`):

```sh
python3 src/devtools/build_portal2_linux.py --run -novid -windowed -w 640 -h 480 +mat_autoload_glshaders 0 +quit
```

## PuzzleMaker

Build with `--no-steam` before running the data tests from the repository
root. The offscreen test also builds with `--no-steam`, starts the supplied
chamber map, places a button, changes its timer, exercises undo and redo,
connects the button to the exit, then saves, reloads and exports the chamber.
It also disables a cube dispenser, moves six wall tiles and checks that undo
restores the chamber dimensions while retaining the previous tile colors.
It adjusts a rail, a piston and an angled panel, resizes glass and grating,
and exports three rows of both hazard variants. It moves a speed gel
dispenser onto a wall, drags the target along the floor and checks the
reloaded trajectory. It also captures the map limits and the two wheel
zoom targets. Screenshots, logs and exports go under
`~/puzzlemaker_bins/`.

```sh
python3 src/devtools/build_portal2_linux.py --no-steam
src/puzzlemaker/tests/run_linux.sh
python3 src/puzzlemaker/tests/run_offscreen.py
# Check Tab, F11, digit keys and undo across a view switch
python3 src/puzzlemaker/tests/run_offscreen.py --keys
# Exercise the Czech DLC labels
PETI_LANGUAGE=czech python3 src/puzzlemaker/tests/run_offscreen.py
```

For a full compile and in-game test, make the stock files from your Portal 2
installation available under `game/`. VBSP reads `portal2.fgd`, `portal.fgd`,
`halflife2.fgd` and `base.fgd` from `game/bin/`. It also searches
`game/sdk_content/maps/instances/p2editor/` for the VMFs, including nested
instances. Symlinks to an external installation work. The Linux tests check
stock instance assembly for a button and a wall-mounted gel bomb automatically
when the data is present. For a longer test, set `PETI_TEST_PALETTE=1` to
compile a separate map for each of the 32 palette slots.

```sh
PETI_TEST_PALETTE=1 src/puzzlemaker/tests/run_linux.sh
python3 src/puzzlemaker/tests/run_offscreen.py --preview
```

This separate scenario places and wires a timed button, saves and reloads
the puzzle, then launches the three compilers through the editor. It waits
for the compiled map to load and checks for a leak file. It checks the
spawn position, walks through the entrance with `+forward` and measures
the new position. It then moves the camera to face the exit and sends the
button a Press input on the local server. The test checks the indicator
and door events in order, including the four-second reset. It saves the
BSP, compiler logs and screenshots alongside the P2C and VMF.

For manual testing, start a map before opening the editor. The main menu
otherwise covers the editor on this build.

```sh
python3 src/devtools/build_portal2_linux.py --run -novid -windowed -w 1280 -h 720 +map puzzlemaker/newchamber
```

After the map loads, enter `puzzlemaker_show 1` in the console. Drag an icon
onto a surface, right-drag to orbit and use the wheel to zoom. Select an item
to edit its properties. Press K and click a receiver to toggle a connection.
Shift selects polarity. C duplicates an item and Shift+R rotates it. Select
either door to switch between solo and cooperative puzzles.

Drag across a wall to select a rectangle or double-click for a connected
surface. P sets a common portal state, O inverts each tile and the square
brackets enable or disable portals. Press - to expand the room or + to add solid tiles.
WASD pans the view, Q/E and R/F orbit it and Home or H resets it. Shift
with a middle or right drag also pans. Ctrl+Z undoes an edit and Ctrl+Shift+Z
redoes it. F9 starts the compiler.

Set `puzzlemaker_zoom_to_mouse` to 0 for centered zoom, 1 for smart zoom
or 2 to follow the cursor in both directions. Ctrl temporarily reverses the
target. In smart mode, scrolling back at the same spot retraces your zoom.
Move the cursor at least 20 pixels before scrolling out to use the center.
Use `puzzlemaker_enable_budget_bar 1` for the map budget and
`puzzlemaker_show_budget_numbers 1` for each resource fraction.

## Current limitations

- Building with Steamworks enabled requires `redistributable_bin/linux64/libsteam_api.so`
  from Steamworks SDK **1.53a** (use `--no-steam` for offline/headless builds
  without Steamworks).
- PuzzleMaker is linked statically. Its [reconstruction ledger](docs/puzzlemaker_reconstruct_ledger.md)
  tracks remaining differences. Compiling complete chambers requires the
  Portal 2 FGD and p2editor VMF instances. The standalone shell test runs
  without these files.
- `src/togl/linuxwin` has not yet been upgraded to the newer CS:GO ToGL layer
  used by macOS (`src/togl/osx`).
- Steam's OpenGL overlay requires X11/XWayland (`SDL_VIDEODRIVER=x11`, set
  automatically by `portal2_linux.sh` when overlay injection is active); native
  Wayland works without the overlay (`PORTAL2_NO_STEAM_OVERLAY=1`).
- Interactive co-op matchmaking, Workshop publishing/downloads and game
  controllers still need broader testing on desktop Linux.
