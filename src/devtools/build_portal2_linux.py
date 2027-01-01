#!/usr/bin/env python3
"""Build the native Linux x86-64 Portal 2 targets and optionally run them."""
import argparse
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
GAME = ROOT.parent / "game"


def validate_linux64_so(path: Path) -> None:
    if not path.is_file():
        raise SystemExit(f"Missing Steamworks library: {path}")
    data = path.read_bytes()
    header = data[:20]
    if len(header) < 20 or header[:4] != b"\x7fELF" or header[4] != 2 or header[5] != 1:
        raise SystemExit(f"{path} is not a 64-bit little-endian ELF shared library")
    e_type, e_machine = struct.unpack_from("<HH", header, 16)
    if e_type != 3 or e_machine != 62:
        raise SystemExit(f"{path} is not an x86-64 ELF shared library (type={e_type}, machine={e_machine})")
    missing = [sym for sym in (b"SteamAPI_Init", b"SteamInternal_GameServer_Init") if sym not in data]
    if missing:
        names = ", ".join(sym.decode() for sym in missing)
        raise SystemExit(f"{path} is missing required Steamworks SDK 1.53a exports: {names}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, default=min(4, os.cpu_count() or 1))
    steam_group = parser.add_mutually_exclusive_group()
    steam_group.add_argument(
        "--steam-api",
        type=Path,
        help="x86-64 Steamworks SDK 1.53a libsteam_api.so (default: reuse game/bin/libsteam_api.so)",
    )
    steam_group.add_argument(
        "--no-steam",
        action="store_true",
        help="Build with /no_steam (disables Steamworks networking, Workshop and overlay)",
    )
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--generate-only", action="store_true", help="Only generate VPC makefiles")
    mode.add_argument("--smoke-test", action="store_true", help="Initialize the launcher subsystems without game data")
    mode.add_argument("--check-content", action="store_true", help="Mount game data and check a map and texture header")
    mode.add_argument("--run", nargs=argparse.REMAINDER, metavar="GAME_ARG",
                      help="Start Portal 2 with the remaining arguments")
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
    pkgs = ["sdl2", "freetype2", "fontconfig", "uuid", "gl", "zlib",
            "libavformat", "libavcodec", "libavutil", "libswscale", "libswresample"]
    subprocess.run(["pkg-config", "--print-errors", "--exists", *pkgs], check=True)

    for directory in (ROOT / "lib/public/linux64", ROOT / "lib/common/linux64", GAME / "bin", GAME / "portal2/bin"):
        directory.mkdir(parents=True, exist_ok=True)

    vpc_flags = ["/linux64"]
    if args.no_steam:
        vpc_flags.append("/no_steam")
    else:
        default_candidates = [GAME / "bin/libsteam_api.so", ROOT / "lib/public/linux64/libsteam_api.so"]
        if args.steam_api is not None:
            steam_api = args.steam_api.expanduser().resolve()
        else:
            steam_api = next((p for p in default_candidates if p.is_file()), default_candidates[0])
            if not steam_api.is_file():
                parser.error(
                    f"Missing {steam_api}. Pass --steam-api /path/to/libsteam_api.so "
                    "(Steamworks SDK 1.53a) or --no-steam."
                )
        validate_linux64_so(steam_api)
        for dest in (ROOT / "lib/public/linux64/libsteam_api.so", GAME / "bin/libsteam_api.so"):
            if not dest.exists() or not steam_api.samefile(dest):
                shutil.copy2(steam_api, dest)

    subprocess.run([sys.executable, ROOT / "devtools/setup_protobuf_linux.py", "-j", str(args.jobs)],
                   cwd=ROOT, check=True)
    subprocess.run([ROOT / "devtools/bin/vpc", *vpc_flags, "/portal2",
                    "+portal2_linux", "/mksln", "portal2_linux64"],
                   cwd=ROOT, env=dict(os.environ, VPC_JOBS=str(args.jobs)), check=True)
    if args.generate_only:
        return
    subprocess.run(["make", "-f", "portal2_linux64.mak", f"-j{args.jobs}", "all-targets"],
                   cwd=ROOT, check=True)
    shutil.copy2(ROOT / "devtools/portal2_linux.sh", GAME / "portal2_linux.sh")

    if args.smoke_test or args.check_content or args.run is not None:
        env = os.environ.copy()
        if args.run is None or not (env.get("DISPLAY") or env.get("WAYLAND_DISPLAY")):
            env["SDL_VIDEODRIVER"] = "offscreen"
            env["SDL_AUDIODRIVER"] = "dummy"
        if args.run is not None:
            command = ["./portal2_linux", "-game", "portal2", "-insecure", *args.run]
        else:
            flag = "-checkcontent" if args.check_content else "-smoketest"
            command = ["./portal2_linux", "-game", "portal2", "-insecure", "-novid", "-nosound", flag]
        os.chdir(GAME)
        os.execve(command[0], command, env)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"{error.cmd[0]} failed with status {error.returncode}")
