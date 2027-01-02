#!/usr/bin/env python3
"""Install or restore a macOS build in a local Steam copy of Portal 2."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from build_portal2_macos import GAME_DLLS, MAP_TOOLS, MODULES
from macos_arch import DEFAULT_GAME, add_arch, package_dir


RECEIPT = ".portal2-macos-install.json"


def signature(path):
    if path.is_symlink() or path.resolve() != path:
        raise ValueError(f"Refusing to follow an installation symlink: {path}")
    if not path.exists():
        return None
    if not path.is_file():
        raise ValueError(f"Expected a regular file: {path}")
    with path.open("rb") as stream:
        return f"{path.stat().st_mode:o}:" + hashlib.file_digest(stream, "sha256").hexdigest()


def architectures(path):
    result = subprocess.run(["lipo", "-archs", path], capture_output=True, text=True)
    if result.returncode:
        raise ValueError(f"Cannot identify architecture of {path}: {result.stderr.strip()}")
    return set(result.stdout.split())


def original(path):
    if path.name.removesuffix(".old") == "portal2.sh":
        # A shell script has no Mach-O header. Identify the library path it sets.
        script = path.read_bytes()
        if b"bin/osx64" in script:
            return False
        if b"bin/osx32" in script:
            return True
    else:
        arch = architectures(path)
        if arch & {"x86_64", "arm64"}:
            return False
        if arch == {"i386"}:
            return True
    raise ValueError(f"Unrecognized installed file, refusing to replace {path}")


def plan(build, game, arch, restore=False):
    if not (game / "portal2/gameinfo.txt").is_file() or not (game / "portal2_osx").is_file():
        raise ValueError(f"Expected a Portal 2 Mac installation at {game}")
    # Restrict installation to the build manifest, even if other files were
    # placed in the output directory. Publish the launch files last.
    paths = [Path("bin/osx64") / f"{name}.dylib" for name in MODULES]
    paths += [Path("portal2/bin/osx64") / f"{name}.dylib" for name in GAME_DLLS]
    paths += [Path("bin") / name for name in MAP_TOOLS]
    paths += [Path("portal2_osx"), Path("portal2.sh")]
    receipt = game / RECEIPT
    records = {}
    if signature(receipt):
        records = json.loads(receipt.read_bytes())
        if not isinstance(records, dict) or not records or set(records) - {str(rel) for rel in paths}:
            raise ValueError(f"Unrecognized installation receipt: {receipt}")
    updated = records.copy()
    changes = []
    for rel in paths:
        src, dst = build / rel, game / rel
        old = dst.with_name(dst.name + ".old")
        current = signature(dst)
        key = str(rel)
        if key in records:
            if not isinstance(records[key], list) or len(records[key]) != 2:
                raise ValueError(f"Invalid installation receipt for {dst}")
            installed, previous = records[key]
            if not isinstance(installed, str) or not installed or (rel.parent == Path(".") and not previous):
                raise ValueError(f"Invalid installation receipt for {dst}")
            if previous is not None and signature(old) != previous:
                raise ValueError(f"Missing or modified backup: {old}")
            if current not in (installed, previous):
                raise ValueError(f"Installed file changed, refusing to replace {dst}")
            if restore:
                if current != previous:
                    changes.append((old if previous else None, dst, None))
                continue
        elif restore:
            # Legacy installs lack a receipt. Only recover verified i386 backups
            # over matching package files. Never remove an untracked file.
            if rel.parent not in (Path("."), Path("bin")):
                continue
            previous = signature(old)
            if previous == current:
                continue
            if previous is None:
                if rel.parent == Path(".") and not original(dst):
                    raise ValueError(f"Missing original launcher backup: {old}")
                continue
            if not original(old) or not os.access(old, os.X_OK) or not current or signature(src) != current:
                raise ValueError(f"Cannot verify legacy backup or installed file: {dst}")
            changes.append((old, dst, None))
            continue
        incoming = signature(src)
        if not incoming:
            raise ValueError(f"Missing build file: {src}")
        if rel.name == "portal2.sh":
            if b"bin/osx64" not in src.read_bytes():
                raise ValueError(f"Expected the osx64 launcher at {src}")
        elif arch not in architectures(src):
            raise ValueError(f"Missing {arch} architecture in {src}")
        if (rel.parent == Path(".") or rel.name in MAP_TOOLS) and not os.access(src, os.X_OK):
            raise ValueError(f"Not executable: {src}")
        if current == incoming:
            continue
        backup = None
        if key not in records:
            previous = current
            if rel.parent == Path(".") and not current:
                raise ValueError(f"Missing original launcher: {dst}")
            if current:
                original(dst)  # Reject unrecognized launchers and binaries.
            saved = signature(old)
            if saved and saved != current:
                raise ValueError(f"Conflicting backup, refusing to overwrite {old}")
            if current and not saved:
                backup = old
        updated[key] = [incoming, previous]
        changes.append((src, dst, backup))
    if restore and records:
        changes.append((None, receipt, None))
    elif updated != records:
        changes.append((json.dumps(updated, indent=2).encode(), receipt, None))
    return changes


def verify_editor_data(game):
    """Check stock map inputs that are deliberately absent from the binary package."""
    for name in ("base", "halflife2", "portal", "portal2"):
        path = game / "bin" / f"{name}.fgd"
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or empty map definitions: {path}")
    items = game / "portal2_dlc2/scripts/editoritems.txt"
    maps = game / "sdk_content/maps"
    # Follow the stock catalogue and nested func_instance references. Restrict
    # matches to local PeTI filenames, even if the user has edited the data.
    reference = re.compile(rb'"(instances/p2editor/[a-zA-Z0-9_-]+\.vmf)"', re.I)
    pending = set(reference.findall(items.read_bytes()))
    if not pending:
        raise ValueError(f"No Puzzle Maker instances in {items}")
    seen = set()
    while pending:
        name = pending.pop()
        path = maps / name.decode("ascii")
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or empty Puzzle Maker instance: {path}")
        seen.add(name)
        pending.update(set(reference.findall(path.read_bytes())) - seen)
    return len(seen)


def install(game, changes):
    # Stage on the destination volume. Keep the previous versions until the
    # last rename succeeds, including when updating an existing 64-bit build.
    with tempfile.TemporaryDirectory(dir=game) as tmp:
        staged = []
        for i, (src, dst, backup) in enumerate(changes):
            dst.parent.mkdir(parents=True, exist_ok=True)
            new = None
            if src is not None:
                new = Path(tmp) / f"{i}.new"
                if isinstance(src, bytes):
                    new.write_bytes(src)
                else:
                    shutil.copy2(src, new)
            previous = None
            if dst.exists():
                previous = Path(tmp) / f"{i}.previous"
                shutil.copy2(dst, previous)
                if backup:
                    os.link(previous, backup)  # Atomic, never replaces an existing .old.
            staged.append((new, dst, previous))
        applied = []
        try:
            for new, dst, previous in staged:
                if new is None:
                    dst.unlink()
                else:
                    new.replace(dst)
                applied.append((dst, previous))
        except OSError:
            for dst, previous in reversed(applied):
                if previous:
                    previous.replace(dst)
                else:
                    dst.unlink()
            raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    add_arch(parser)
    parser.add_argument("--game-dir", type=Path, default=DEFAULT_GAME, help="Steam Portal 2 directory")
    parser.add_argument("--configuration", choices=("Release", "Debug"), default="Release")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--restore", action="store_true", help="Revert the installation using the .old backups")
    mode.add_argument("--verify", action="store_true", help="Check installed binaries and stock Puzzle Maker data without writing")
    parser.add_argument("--dry-run", action="store_true", help="Check all files without changing anything")
    args = parser.parse_args()
    game = args.game_dir.expanduser().resolve()
    print(f"Portal 2: {game}")
    changes = plan(package_dir(args.arch, args.configuration), game, args.arch, args.restore)
    if args.verify:
        if changes:
            sys.exit(f"Installation differs from the package at {changes[0][1]}. Run --dry-run for details.")
        count = verify_editor_data(game)
        print(f"Installed files match {args.arch} {args.configuration}. Found 4 FGDs and {count} referenced instances.")
        return
    for src, dst, backup in changes:
        if backup:
            print(f"Backup: {backup.relative_to(game)}")
        action = "Remove" if src is None else "Restore" if args.restore else "Install"
        print(f"{action}: {dst.relative_to(game)}")
    if args.dry_run:
        print(f"Dry run: {len(changes)} files would change.")
    elif changes:
        install(game, changes)
        print(f"Changed {len(changes)} files.")
    else:
        print("Already up to date.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"Installation failed: {error}")
