# FFmpeg 6.1.6 for macOS and Windows x64

The macOS port (and the experimental Windows x64 build) uses
[FFmpeg](https://ffmpeg.org/), copyright the FFmpeg developers, to decode
Bink video and audio. The configuration used here is licensed under the
[GNU Lesser General Public License, version 2.1 or later](COPYING.LGPLv2.1).
That license applies to FFmpeg and does not grant rights to Valve's code or data.

## What the build uses

[ffmpeg_build.py](../../devtools/ffmpeg_build.py) downloads the
[upstream source archive](https://ffmpeg.org/releases/ffmpeg-6.1.6.tar.xz),
checks its SHA-256 digest and extracts it without source patches. This
directory contains the notice and license only.

```text
SHA-256  d4fcb164028dd3beee5d92c0ac72e46aac6973c75ea12dc14de07bf8f407370a
```

The shared configuration disables GPL, version 3 and nonfree components
with `--disable-gpl`, `--disable-version3` and `--disable-nonfree`. It enables
the Bink and AVI demuxers, Bink and raw video decoders, Bink DCT and RDFT
audio decoders, file input, resampling and scaling. Networking and command-line
programs are disabled.

| Target | Build directory | How the [video module](../../avi/valve_avi.vpc) links FFmpeg |
| --- | --- | --- |
| macOS Intel | `src/build/ffmpeg-intel/` | `valve_avi.dylib` links static libraries |
| macOS Apple Silicon | `src/build/ffmpeg-arm64/` | `valve_avi.dylib` links static libraries |
| Windows x64 (experimental) | `src/build/ffmpeg-win64/` | `valve_avi.dll` uses five shared DLLs |

Each build directory contains the sources and upstream license files in
`ffmpeg-6.1.6/`. Check `FFMPEG_LICENSE` in `obj/config.h` for the configured
license. Both ports use `libavformat`, `libavcodec`, `libavutil`,
`libswresample` and `libswscale`.

## macOS

[setup_ffmpeg_macos.py](../../devtools/setup_ffmpeg_macos.py) builds the
static archives in `install/lib/` and checks their architecture with `lipo`.
`valve_avi.dylib` links them **statically**, and AudioQueue plays the decoded
stereo audio.

## Windows x64 (experimental)

The [Windows build](../../../BUILD_WINDOWS.md) runs
[setup_ffmpeg_win64.py](../../devtools/setup_ffmpeg_win64.py) for
`valve_avi`. It uses MSVC, Git for Windows' Bash and a checksum-verified
MSYS2 GNU Make executable extracted into the build directory. No system
FFmpeg installation is needed.

The build copies `avcodec-60.dll`, `avformat-60.dll`, `avutil-58.dll`,
`swresample-4.dll` and `swscale-7.dll` from `install/bin/` into
`game/bin/x64/`. The staging script copies them alongside `valve_avi.dll`
in the test game's `bin/x64/`. XAudio2 plays the decoded stereo audio.
See `src/build/win64/ffmpeg.log` if setup fails.

## Distribution

This project publishes source code only. The installation package is built locally
for personal installation. Redistributing a linked build would require a
separate review of [LGPL sections 5 and 6](COPYING.LGPLv2.1), including
notices, corresponding library source and a way for recipients to relink
with a modified FFmpeg. See [FFmpeg's licensing guidance](https://ffmpeg.org/legal.html).
Permissions for Steamworks, the game and other components must be assessed
separately.
