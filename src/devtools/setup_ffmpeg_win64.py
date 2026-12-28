"""Build FFmpeg with the x64 MSVC environment and Git for Windows' shell."""
import os
from pathlib import Path
import shutil
import subprocess

from ffmpeg_build import download, libraries, options, prepare_source, version

work = Path(__file__).resolve().parents[1] / "build/ffmpeg-win64"
git = shutil.which("git")
shell = Path(git).resolve().parents[1] / "usr/bin/bash.exe" if git else None
if not shell or not shell.is_file():
    raise SystemExit("Install Git for Windows and add its cmd directory to PATH.")
if os.environ.get("VSCMD_ARG_TGT_ARCH") != "x64":
    raise SystemExit("Run setup_ffmpeg_win64.py from an x64 Native Tools Command Prompt.")

source = prepare_source(work)
# Git supplies the MSYS runtime and POSIX tools, but not GNU Make.
package = download(work, "https://repo.msys2.org/msys/x86_64/make-4.4.1-3-x86_64.pkg.tar.zst",
                   "af0bdba17f06fe037f0194069adaa31a8fe45f1a11381501896aea1fae37bd5d")
subprocess.run(["tar.exe", "xf", package, "usr/bin/make.exe"], cwd=work, check=True)
build = work / "obj"
build.mkdir(exist_ok=True)
env = os.environ.copy()
env["PATH"] = os.pathsep.join((str(work / "usr/bin"), env["PATH"], str(shell.parent)))
# Prefer Microsoft's link.exe to the POSIX link utility, and Git's bash to WSL.
command = """
set -e
export PATH="$(dirname "$(which cl)")":../usr/bin:/usr/bin:$PATH
/usr/bin/bash "$@"
make -j8
make install
"""
subprocess.run([shell, "-c", command, "build", f"../{source.name}/configure",
                "--prefix=../install", "--arch=x86_64", "--toolchain=msvc", "--target-os=win32",
                "--enable-shared", "--disable-static", *options], cwd=build, env=env, check=True)
for name in libraries:
    directory = work / "install/bin"
    if not (directory / f"{name}.lib").is_file() or not list(directory.glob(f"{name}-*.dll")):
        raise SystemExit(f"Missing FFmpeg output for {name}")
print(f"Prepared FFmpeg {version} at {work / 'install'}. Source and licenses retained at {source}")
