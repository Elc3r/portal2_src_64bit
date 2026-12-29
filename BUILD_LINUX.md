# Linux x86-64 development build

The Linux target builds all 59 native x86-64 Portal 2 targets from source,
including the launcher, engine, matchmaking, client, server, vendored libpng
and supporting libraries. By default it builds with `/no_steam`, SDL2, ToGL,
vendored Protobuf 2.3.0 and the same FFmpeg movie decoder as macOS and Windows.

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
the prebuilt libraries in the `src/lib` submodule. No Steam client or Steam
runtime library is required for the default `/no_steam` build.

## Build and test

Run from the repository root.

```sh
python3 src/devtools/build_portal2_linux.py --smoke-test
```

The script builds the vendored Protobuf 2.3.0 compiler (`protoc`) and static
runtime (`libprotobuf.a`), generates GNU Make projects for the `portal2_linux`
group and builds `game/portal2_linux`, the engine libraries in `game/bin/`,
`client.so`, `server.so` and `matchmaking.so` in `game/portal2/bin/` and stages
`game/portal2_linux.sh`. Use `-j 2` to limit parallel jobs, `--generate-only`
to stop after VPC, or omit all options to build without launching.

To build with Steamworks enabled instead of `/no_steam`, pass a 64-bit Linux
Steamworks SDK 1.53a `libsteam_api.so`:

```sh
python3 src/devtools/build_portal2_linux.py --steam-api /path/to/libsteam_api.so
```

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

## Current limitations

- The default build uses `/no_steam` (Steamworks networking, achievements,
  Workshop and the Economy store are disabled unless built with `--steam-api`).
- The 32-bit-only `puzzlemaker_lib` editor library is excluded, as on macOS and
  Windows x64.
- `src/togl/linuxwin` has not yet been upgraded to the newer CS:GO ToGL layer
  used by macOS (`src/togl/osx`).
- Interactive desktop windowing (X11/Wayland), live hardware GPU rendering,
  audio output, controllers and live Steam co-op/Workshop still need testing on
  a desktop Linux session.
