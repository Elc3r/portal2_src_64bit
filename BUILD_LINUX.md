# Linux x86-64 development build

The Linux target builds the launcher, engine and supporting libraries from
source. It uses the existing VPC `/no_steam` configuration, SDL2, ToGL and the
same FFmpeg movie decoder as macOS and Windows. The client, server and
matchmaking modules still need porting before the game is playable.

## Prerequisites

Use an x86-64 Linux checkout with no spaces in the path. The following
packages cover the build and headless test on Ubuntu 26.04.

```sh
sudo apt install build-essential clang python3 perl pkg-config uuid-dev \
    libsdl2-dev libgl-dev libegl1 libegl-mesa0 libgl1-mesa-dri \
    libfontconfig-dev libfreetype-dev libavformat-dev libavcodec-dev \
    libavutil-dev libswscale-dev libswresample-dev
```

The build uses GCC for VPC and Clang for the runtime. You can skip the
prebuilt libraries in the `src/lib` submodule. No Steam client or Steam
runtime library is required.

## Build and test

Run from the repository root.

```sh
python3 src/devtools/build_portal2_linux.py --smoke-test
```

The script generates GNU Make projects for the `portal2_linux` group and
builds `game/portal2_linux` and the shared libraries in `game/bin/`.
Use `-j 2` to limit parallel jobs, `--generate-only` to stop after VPC,
or omit all options to build without launching.

The smoke test loads `engine.so` and `valve_avi.so`, initializes the local
filesystem, SDL/OpenGL, input, VPhysics and VScript, then shuts down.
It uses SDL's offscreen driver and requires working EGL and desktop OpenGL.
Mesa software rendering works on a VM without a desktop session.

## Check a local copy of the game data

Keep the original directory layout under `game/`. Copy the content directories
from your Portal 2 installation, including `portal2/`, `platform/`, `update/`,
the installed `portal2_dlc*` directories and any language packs. Leave out
platform binaries, launchers, saves and personal settings. Keep the VPK index
and all numbered chunks together. Git ignores local game data.

```sh
python3 src/devtools/build_portal2_linux.py --check-content
```

This mounts the search paths in `game/portal2/gameinfo.txt` and checks two
four-byte file signatures through the engine filesystem. In a stock install,
`maps/sp_a1_intro1.bsp` is a loose map and `materials/debug/blue4x4.vtf` is a
texture inside `pak01`. The test reads the headers without starting gameplay.

To diagnose normal startup, pass the game arguments after `--run`.

```sh
python3 src/devtools/build_portal2_linux.py --run -textmode +quit
```

The script supplies `-game portal2 -insecure -novid -nosound` and selects
offscreen video when no display is present. Steam services and Workshop are
disabled. Without game data the engine stops at the missing game configuration.
With the data in place, the current build initializes graphics and exits with
code 100 and `Could not load library matchmaking`. The engine needs
`matchmaking.so` before it can load the client and server modules, even for
single-player startup.
