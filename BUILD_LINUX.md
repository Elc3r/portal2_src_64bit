# Linux x86-64 development build

The Linux target builds all 58 native x86-64 Portal 2 targets from source,
including the launcher, engine, matchmaking, client, server and supporting
libraries. It uses the VPC `/no_steam` configuration, SDL2, ToGL, vendored
Protobuf 2.3.0 and the same FFmpeg movie decoder as macOS and Windows.

## Prerequisites

Use an x86-64 Linux checkout with no spaces in the path. The following
packages cover the build and headless test on Ubuntu 26.04.

```sh
sudo apt install build-essential clang python3 perl pkg-config uuid-dev \
    libsdl2-dev libgl-dev libegl1 libegl-mesa0 libgl1-mesa-dri \
    libfontconfig-dev libfreetype-dev libavformat-dev libavcodec-dev \
    libavutil-dev libswscale-dev libswresample-dev
```

The build uses GCC for VPC and Clang for Protobuf and the runtime. You can skip
the prebuilt libraries in the `src/lib` submodule. No Steam client or Steam
runtime library is required.

## Build and test

Run from the repository root.

```sh
python3 src/devtools/build_portal2_linux.py --smoke-test
```

The script builds the vendored Protobuf 2.3.0 compiler (`protoc`) and static
runtime (`libprotobuf.a`), generates GNU Make projects for the `portal2_linux`
group and builds `game/portal2_linux`, the engine libraries in `game/bin/` and
`client.so`, `server.so` and `matchmaking.so` in `game/portal2/bin/`. Use
`-j 2` to limit parallel jobs, `--generate-only` to stop after VPC, or omit all
options to build without launching.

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

Pass game arguments after `--run` to start Portal 2:

```sh
python3 src/devtools/build_portal2_linux.py --run -windowed -w 800 -h 600 +mat_autoload_glshaders 0 +map sp_a1_intro4
```

The script supplies `-game portal2 -insecure -novid -nosound` and selects
offscreen video and dummy audio automatically when neither `DISPLAY` nor
`WAYLAND_DISPLAY` is set. For a quick headless startup and shutdown check, run:

```sh
python3 src/devtools/build_portal2_linux.py --run -windowed -w 640 -h 480 +mat_autoload_glshaders 0 +quit
```

## Current limitations

- Built with `/no_steam`: Steamworks networking, achievements, Workshop and the
  in-game Economy store are disabled.
- The 32-bit-only `puzzlemaker_lib` editor library is excluded, as on macOS and
  Windows x64.
- Interactive desktop windowing, audio playback and controller input still need
  testing on a real Linux desktop session.
