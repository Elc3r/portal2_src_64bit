#!/usr/bin/env python3
"""Back up or restore one Portal 2 user's editable chambers locally. Quit Portal 2 first."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
import zipfile
import zlib


def default_game():
    if sys.platform == "darwin":
        steam = Path.home() / "Library/Application Support/Steam"
    elif sys.platform == "win32":
        steam = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Steam"
    else:
        steam = Path.home() / ".local/share/Steam"
    return steam / "steamapps/common/Portal 2"


def puzzle_root(game):
    if not (game / "portal2/gameinfo.txt").is_file():
        raise ValueError(f"Expected a Portal 2 installation at {game}. Specify --game-dir or --puzzles-dir.")
    return game / ("update" if (game / "update").is_dir() else "portal2") / "puzzles"


def digest(path):
    if path.is_symlink() or not path.is_file():
        raise ValueError(f"Expected a regular file: {path}")
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").digest()


def contents(archive):
    # Read only the flat account directory we write. Never extract arbitrary paths.
    entries = {}
    users = set()
    for entry in archive.infolist():
        match = re.fullmatch(r"puzzles/([0-9]{1,20})/([a-zA-Z0-9_-]+\.(?:p2c|jpg))", entry.filename)
        if not match or entry.file_size == 0:
            raise ValueError(f"Invalid or empty archive member: {entry.filename}")
        user, name = match.groups()
        users.add(user)
        if name.lower() in entries:
            raise ValueError(f"Duplicate chamber file: {name}")
        entries[name.lower()] = entry
    if len(users) != 1:
        raise ValueError("Expected chambers from exactly one account")
    for name in entries:
        if name.endswith(".jpg") and name[:-4] + ".p2c" not in entries:
            raise ValueError(f"Thumbnail without a chamber: {name}")
    return users.pop(), entries


def backup(root, output, user=None):
    if output.suffix.lower() != ".zip":
        raise ValueError("Choose a new .zip file for the backup")
    if not user:
        accounts = [p.name for p in root.iterdir() if re.fullmatch("[0-9]{1,20}", p.name)
                    and p.is_dir() and not p.is_symlink() and any(p.glob("*.p2c"))]
        if len(accounts) != 1:
            raise ValueError(f"Found {len(accounts)} accounts with chambers in {root}. Specify --user.")
        user = accounts[0]
    if not re.fullmatch("[0-9]{1,20}", user) or (root / user).is_symlink():
        raise ValueError("Expected a numeric user directory without symlinks")
    folder = root / user
    sources = {}
    for puzzle in sorted(folder.glob("*.p2c")):
        sources[puzzle.name] = puzzle
        image = puzzle.with_suffix(".jpg")
        if image.exists() or image.is_symlink():
            sources[image.name] = image
    if not sources:
        raise ValueError(f"No chambers found in {folder}")
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        staged = Path(tmp) / "backup.zip"
        with zipfile.ZipFile(staged, "x", zipfile.ZIP_DEFLATED) as archive:
            for name, path in sources.items():
                if path.is_symlink() or not path.is_file():
                    raise ValueError(f"Expected a regular file: {path}")
                archive.write(path, f"puzzles/{user}/{name}")
        with zipfile.ZipFile(staged) as archive:
            _, entries = contents(archive)
            for entry in entries.values():
                path = sources[Path(entry.filename).name]
                with archive.open(entry) as stream:
                    if hashlib.file_digest(stream, "sha256").digest() != digest(path):
                        raise ValueError(f"File changed while backing up: {path}")
        staged.chmod(0o600)
        os.link(staged, output)  # Exclusive even if another backup just finished.
    print(f"Verified {len(sources)} files in {output}")


def restore(root, source, apply=False):
    with zipfile.ZipFile(source) as archive:
        user, entries = contents(archive)
        folder = root / user
        if folder.is_symlink() or root.is_symlink():
            raise ValueError(f"Refusing a linked destination: {folder}")
        # Verify every ZIP member, including those already present, before writing.
        additions = []
        for entry in entries.values():
            dest = folder / Path(entry.filename).name
            if dest.suffix == ".p2c" and dest.with_suffix(".jpg").name.lower() not in entries:
                # Do not silently attach an unrelated thumbnail to an imported puzzle.
                image = dest.with_suffix(".jpg")
                if not dest.exists() and (image.exists() or image.is_symlink()):
                    raise ValueError(f"Unmatched local thumbnail: {image}. Nothing restored.")
            with archive.open(entry) as stream:
                expected = hashlib.file_digest(stream, "sha256").digest()
            if dest.exists() or dest.is_symlink():
                if digest(dest) != expected:
                    raise ValueError(f"Different local file: {dest}. Nothing restored.")
            else:
                additions.append((entry, dest, expected))
        print(f"{folder}: {len(entries)-len(additions)} identical, {len(additions)} to add")
        for _, dest, _ in additions:
            print(f"  + {dest.name}")
        if not apply or not additions:
            return
        folder.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=folder) as tmp:
            for entry, dest, expected in additions:
                staged = Path(tmp) / dest.name
                with archive.open(entry) as data, staged.open("xb") as out:
                    shutil.copyfileobj(data, out)
                if digest(staged) != expected:
                    raise ValueError(f"Verification failed: {dest.name}")
            added = []
            try:
                for _, dest, _ in additions:
                    os.link(Path(tmp) / dest.name, dest)
                    added.append(dest)
            except OSError:
                for dest in reversed(added):
                    if dest.exists() and dest.samefile(Path(tmp) / dest.name):
                        dest.unlink()
                raise
        print(f"Restored {len(added)} files")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("backup", "restore"))
    parser.add_argument("archive", type=Path)
    location = parser.add_mutually_exclusive_group()
    location.add_argument("--game-dir", type=Path, default=default_game(), help="Portal 2 installation")
    location.add_argument("--puzzles-dir", type=Path, help="Override the puzzles directory containing numeric user folders")
    parser.add_argument("--user", help="Numeric folder name for backup when multiple accounts share a machine")
    parser.add_argument("--apply", action="store_true", help="Restore missing files (default is a preview)")
    args = parser.parse_args()
    if (args.action == "backup" and args.apply) or (args.action == "restore" and args.user):
        parser.error("--apply is for restore only and --user is for backup only")
    root = args.puzzles_dir.expanduser() if args.puzzles_dir else puzzle_root(args.game_dir.expanduser())
    if args.action == "backup":
        backup(root, args.archive.expanduser(), args.user)
    else:
        restore(root, args.archive.expanduser(), args.apply)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, zipfile.BadZipFile, zlib.error) as error:
        sys.exit(f"Chamber transfer failed: {error}")
