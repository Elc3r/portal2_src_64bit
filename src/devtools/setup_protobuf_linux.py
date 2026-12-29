#!/usr/bin/env python3
"""Build the vendored Protobuf 2.3.0 compiler and static runtime for Linux x86-64."""
import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--configuration", choices=("Debug", "Release"), default="Release")
    parser.add_argument("-j", "--jobs", type=int, default=min(4, os.cpu_count() or 1))
    args = parser.parse_args()
    if sys.platform != "linux" or platform.machine() != "x86_64":
        parser.error("Use an x86-64 Linux host")

    root = Path(__file__).resolve().parent.parent
    work = root / "build/protobuf-linux"
    source = work / "source"
    vendored = root / "thirdparty/protobuf-2.3.0"

    # Normalize the archived CRLF scripts in a build copy; keep original sources intact.
    refresh_autotools = False
    for path in vendored.rglob("*"):
        destination = source / path.relative_to(vendored)
        if path.is_dir():
            destination.mkdir(parents=True, exist_ok=True)
        elif path.is_file():
            data = path.read_bytes()
            if b"\0" not in data:
                data = data.replace(b"\r\n", b"\n")
            if not destination.is_file() or destination.read_bytes() != data:
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(data)
                shutil.copystat(path, destination)
                if path.name == "configure" or path.suffix in (".ac", ".am", ".m4", ".in"):
                    refresh_autotools = True
    if refresh_autotools:
        for name in ("aclocal.m4", "configure", "config.h.in", "Makefile.in", "src/Makefile.in"):
            (source / name).touch(exist_ok=True)

    directory = work / args.configuration
    directory.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.update(CC="clang", CXX="clang++")
    flags = "-m64 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -std=gnu++11 -Wno-deprecated-declarations"
    flags += " -O0 -g" if args.configuration == "Debug" else " -O2 -DNDEBUG"
    env.update(CFLAGS="-m64 -fPIC", CXXFLAGS=flags, LDFLAGS="-m64")

    command = [
        "sh",
        str(source / "configure"),
        "--disable-shared",
        "--enable-static",
        "--disable-dependency-tracking",
        "--without-zlib",
    ]
    settings = {
        "configure": command,
        **{key: env.get(key, "") for key in ("CC", "CXX", "CFLAGS", "CXXFLAGS", "LDFLAGS")},
    }
    stamp = directory / "configure-settings.json"
    previous = json.loads(stamp.read_text()) if stamp.is_file() else None
    configured = (directory / "Makefile").is_file()
    if not configured or previous != settings:
        subprocess.run(command, cwd=directory, env=env, check=True)
        if configured:
            subprocess.run(["make", "-C", "src", "clean"], cwd=directory, check=True)
        stamp.write_text(json.dumps(settings, indent=2) + "\n")

    subprocess.run(["make", "-C", "src", f"-j{args.jobs}", "libprotobuf.la", "protoc"], cwd=directory, check=True)

    protoc = directory / "src/protoc"
    version = subprocess.run([str(protoc), "--version"], capture_output=True, text=True)
    # Protobuf 2.3.0 reports informational --version as exit 0 or 1.
    if version.returncode not in (0, 1) or version.stdout.strip() != "libprotoc 2.3.0":
        raise SystemExit(f"Unexpected protoc: {version.stdout}{version.stderr}")
    print(version.stdout.strip())

    published_protoc = work / "protoc"
    shutil.copy2(protoc, published_protoc)

    library = directory / "src/.libs/libprotobuf.a"
    published = root / "lib/public/linux64"
    published.mkdir(parents=True, exist_ok=True)
    shutil.copy2(library, published / "libprotobuf.a")
    print(f"Prepared native protoc and {args.configuration} x86_64 Protobuf 2.3.0: {published / 'libprotobuf.a'}")


if __name__ == "__main__":
    main()
