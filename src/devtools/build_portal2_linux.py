#!/usr/bin/env python3
"""Build the native Linux x86-64 startup targets and optionally run them offscreen."""
import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
GAME = ROOT.parent / "game"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, default=min(4, os.cpu_count() or 1))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--generate-only", action="store_true", help="Only generate VPC makefiles")
    mode.add_argument("--smoke-test", action="store_true", help="Initialize the launcher subsystems without game data")
    mode.add_argument("--check-content", action="store_true", help="Mount game data and check a map and texture header")
    mode.add_argument("--run", nargs=argparse.REMAINDER, metavar="GAME_ARG",
                      help="Attempt normal startup with the remaining arguments (requires engine.so)")
    args = parser.parse_args()
    if sys.platform != "linux" or platform.machine() != "x86_64":
        parser.error("Use an x86-64 Linux host")
    if any(c.isspace() for c in str(ROOT)):
        parser.error("VPC makefiles require a checkout path without spaces")
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    for tool in ("make", "g++", "clang", "clang++", "ar", "pkg-config", "perl"):
        if not shutil.which(tool):
            parser.error(f"Missing {tool}. See BUILD_LINUX.md for prerequisites.")
    subprocess.run(["pkg-config", "--print-errors", "--exists", "sdl2", "freetype2", "fontconfig", "uuid", "gl",
                    "libavformat", "libavcodec", "libavutil", "libswscale", "libswresample"], check=True)

    for directory in (ROOT / "lib/public/linux64", ROOT / "lib/common/linux64", GAME / "bin", GAME / "portal2/bin"):
        directory.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, ROOT / "devtools/setup_protobuf_linux.py", "-j", str(args.jobs)],
                   cwd=ROOT, check=True)
    subprocess.run([ROOT / "devtools/bin/vpc", "/linux64", "/no_steam", "/portal2",
                    "+portal2_linux", "/mksln", "portal2_linux64"],
                   cwd=ROOT, env=dict(os.environ, VPC_JOBS=str(args.jobs)), check=True)
    if args.generate_only:
        return
    subprocess.run(["make", "-f", "portal2_linux64.mak", f"-j{args.jobs}", "all-targets"],
                   cwd=ROOT, check=True)

    if args.smoke_test or args.check_content or args.run is not None:
        env = os.environ.copy()
        if args.run is None or not (env.get("DISPLAY") or env.get("WAYLAND_DISPLAY")):
            env["SDL_VIDEODRIVER"] = "offscreen"
            env["SDL_AUDIODRIVER"] = "dummy"
        options = args.run if args.run is not None else ["-checkcontent" if args.check_content else "-smoketest"]
        command = ["./portal2_linux", "-game", "portal2", "-insecure", "-novid", "-nosound", *options]
        os.chdir(GAME)
        os.execve(command[0], command, env)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"{error.cmd[0]} failed with status {error.returncode}")
