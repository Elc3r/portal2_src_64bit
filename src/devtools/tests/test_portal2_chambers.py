"""Chamber backups are independent of the running game and Steam."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import portal2_chambers as chambers


class ChamberTransferTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.game = Path(tmp.name) / "Portal 2"
        (self.game / "portal2").mkdir(parents=True)
        (self.game / "portal2/gameinfo.txt").touch()
        self.root = self.game / "update/puzzles"
        self.src = self.root / "123"
        self.src.mkdir(parents=True)
        self.dest = self.game.parent / "other/puzzles"
        self.dst = self.dest / "123"
        self.archive = self.game.parent / "chambers.zip"
        self.files = {"10.p2c": b'"FileID" "0xFEDCBA9876543210"\r\n', "10.jpg": b"jpeg",
                      "autosave.p2c": b"unsaved"}
        for name, data in self.files.items():
            (self.src / name).write_bytes(data)

    def test_roundtrip(self):
        for name in ("10.bsp", "10.p2c.tmp", "10.p2c_9", "preview.jpg", "11.jpg", "10.capture.jpg"):
            (self.src / name).write_bytes(b"ignore")
        chambers.backup(chambers.puzzle_root(self.game), self.archive)
        chambers.restore(self.dest, self.archive)
        self.assertFalse(self.dest.exists())
        chambers.restore(self.dest, self.archive, apply=True)
        self.assertEqual({p.name: p.read_bytes() for p in self.dst.iterdir()}, self.files)
        (self.dst / "10.jpg").unlink()
        chambers.restore(self.dest, self.archive, apply=True)
        with patch.object(os, "link", side_effect=AssertionError):
            chambers.restore(self.dest, self.archive, apply=True)

    def test_account_selection_and_no_overwrite(self):
        (self.root / "456").mkdir()
        (self.root / "456/10.p2c").write_bytes(b"other")
        with self.assertRaisesRegex(ValueError, "2 accounts"):
            chambers.backup(self.root, self.archive)
        chambers.backup(self.root, self.archive, "123")
        data = self.archive.read_bytes()
        with self.assertRaises(FileExistsError):
            chambers.backup(self.root, self.archive, "456")
        self.assertEqual(self.archive.read_bytes(), data)
        chambers.restore(self.dest, self.archive, apply=True)
        self.assertFalse((self.dest / "456").exists())

    def test_conflict_blocks_entire_restore(self):
        chambers.backup(self.root, self.archive)
        self.dst.mkdir(parents=True)
        for name in ("autosave.p2c", "10.jpg", "10.p2c", "autosave.jpg"):
            with self.subTest(name=name):
                path = self.dst / name
                path.write_bytes(b"local")
                with self.assertRaises(ValueError):
                    chambers.restore(self.dest, self.archive, apply=True)
                self.assertEqual(list(self.dst.iterdir()), [path])
                self.assertEqual(path.read_bytes(), b"local")
                path.unlink()

    def test_failed_restore(self):
        chambers.backup(self.root, self.archive)
        link = os.link

        def fail_second(src, dest):
            if dest.name == "10.jpg":
                raise OSError("no space")
            link(src, dest)

        with patch.object(os, "link", fail_second), self.assertRaises(OSError):
            chambers.restore(self.dest, self.archive, apply=True)
        self.assertFalse(list(self.dst.iterdir()))

    def test_bad_zip(self):
        with zipfile.ZipFile(self.archive, "w") as archive:
            archive.writestr("puzzles/123/10.p2c", b"original")
        self.archive.write_bytes(self.archive.read_bytes().replace(b"original", b"modified"))
        with self.assertRaises(zipfile.BadZipFile):
            chambers.restore(self.dest, self.archive, apply=True)
        self.assertFalse(self.dest.exists())

    def test_unexpected_members(self):
        for name in ("../10.p2c", "puzzles/123/../10.p2c", "puzzles/123/file.exe",
                     "puzzles/123/10.jpg", "puzzles/456/b.p2c", "puzzles/123/A.p2c"):
            with self.subTest(member=name):
                with zipfile.ZipFile(self.archive, "w") as archive:
                    archive.writestr("puzzles/123/a.p2c", b"one")
                    archive.writestr(name, b"two")
                with self.assertRaises(ValueError):
                    chambers.restore(self.dest, self.archive, apply=True)
                self.assertFalse(self.dest.exists())

    def test_linked_folder(self):
        chambers.backup(self.root, self.archive)
        self.dest.mkdir(parents=True)
        self.dst.symlink_to(self.src, target_is_directory=True)
        with self.assertRaises(ValueError):
            chambers.restore(self.dest, self.archive, apply=True)
        with self.assertRaises(ValueError):
            chambers.backup(self.dest, self.archive, "123")


if __name__ == "__main__":
    unittest.main()
