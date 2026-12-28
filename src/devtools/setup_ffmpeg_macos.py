#!/usr/bin/env python3
"""Build pinned, minimal LGPL FFmpeg libraries for the VPC macOS target."""
import argparse
import os
import subprocess

from ffmpeg_build import libraries, options, prepare_source, version
from macos_arch import add_arch, ffmpeg_dir

parser = argparse.ArgumentParser(description=__doc__)
add_arch(parser)
args = parser.parse_args()
work = ffmpeg_dir(args.arch)
source = prepare_source(work)
prefix = work / "install"
build = work / "obj"
build.mkdir(exist_ok=True)
command = [str(source / "configure"), f"--prefix={prefix}", "--arch=aarch64" if args.arch == "arm64" else "--arch=x86_64",
           "--target-os=darwin", "--enable-cross-compile", "--cc=clang", "--cxx=clang++",
           f"--extra-cflags=-arch {args.arch} -mmacosx-version-min=12.0",
           f"--extra-ldflags=-arch {args.arch} -mmacosx-version-min=12.0",
           "--disable-shared", "--enable-static", "--enable-pic", *options]
subprocess.run(command, cwd=build, check=True)
subprocess.run(["make", f"-j{min(os.cpu_count() or 2, 8)}"], cwd=build, check=True)
subprocess.run(["make", "install"], cwd=build, check=True)
for library in libraries:
    subprocess.run(["lipo", "-verify_arch", args.arch, str(prefix / f"lib/lib{library}.a")], check=True)
print(f"Prepared FFmpeg {version} at {prefix}; source and licenses retained at {source}")
