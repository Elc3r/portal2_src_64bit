"""Exercise installer transactions in disposable folders without macOS or Steam."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import install_portal2_macos as installer


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(content)
    path.chmod(0o755)


def snapshot(root):
    return {str(p.relative_to(root)): (p.stat().st_mode, p.read_bytes())
            for p in root.rglob("*") if p.is_file()}


class InstallerTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        base = Path(tmp.name).resolve()
        self.game, self.build = base / "Portal 2", base / "package"
        # Use the first word of each fixture binary as its simulated lipo output.
        self.enterContext(patch.object(installer, "architectures",
                                       lambda p: {p.read_text().split()[0]}))
        write(self.game / "portal2/gameinfo.txt", b"stock")
        write(self.game / "portal2_osx", b"i386 original")
        write(self.game / "portal2.sh", b"bin/osx32")
        write(self.game / "bin/vbsp_osx", b"i386 vbsp")
        write(self.game / "bin/osx64/extra.dylib", b"user")
        write(self.game / "portal2/puzzles/1/keep.p2c", b"personal")
        write(self.build / "portal2.sh", b"bin/osx64")
        write(self.build / "portal2_osx", b"arm64 launcher")
        for name in installer.MAP_TOOLS:
            write(self.build / "bin" / name, b"arm64 tool")
        for name in installer.MODULES:
            write(self.build / "bin/osx64" / f"{name}.dylib", b"arm64 engine")
        for name in installer.GAME_DLLS:
            write(self.build / "portal2/bin/osx64" / f"{name}.dylib", b"arm64 mod")

    def plan(self, restore=False):
        return installer.plan(self.build, self.game, "arm64", restore)

    def test_verify_installed_editor(self):
        argv = ["installer", "--verify", "--game-dir", str(self.game), "--arch", "arm64"]
        items = self.game / "portal2_dlc2/scripts/editoritems.txt"
        folder = self.game / "sdk_content/maps/instances/p2editor"
        write(items, b'"Name" "instances/p2editor/entrance.vmf"')
        write(folder / "entrance.vmf", b'"file" "instances/p2editor/door.vmf"')
        for name in ("base", "halflife2", "portal", "portal2"):
            write(self.game / f"bin/{name}.fgd", b"stock")
        with patch.object(installer, "package_dir", return_value=self.build), patch.object(sys, "argv", argv):
            before = snapshot(self.game)
            with self.assertRaisesRegex(SystemExit, "differs"):
                installer.main()
            self.assertEqual(snapshot(self.game), before)
            installer.install(self.game, self.plan())
            with self.assertRaisesRegex(ValueError, "door.vmf"):
                installer.main()
            write(folder / "door.vmf", b'"file" "instances/p2editor/entrance.vmf"')
            before = snapshot(self.game)
            installer.main()
            self.assertEqual(snapshot(self.game), before)
            (self.game / "bin/base.fgd").unlink()
            with self.assertRaisesRegex(ValueError, "base.fgd"):
                installer.main()

    def test_roundtrip(self):
        stock = snapshot(self.game)
        changes = self.plan()
        self.assertEqual(snapshot(self.game), stock)
        installer.install(self.game, changes)
        self.assertFalse(self.plan())
        write(self.build / "bin/vbsp_osx", b"arm64 update")
        installer.install(self.game, self.plan())
        self.build.rename(self.build.with_suffix(".removed"))
        installer.install(self.game, self.plan(restore=True))
        restored = snapshot(self.game)
        for key in ("portal2.sh", "portal2_osx", "bin/vbsp_osx"):
            self.assertEqual(restored.pop(key + ".old"), stock[key])
        self.assertEqual(restored, stock)
        self.assertFalse(self.plan(restore=True))

    def test_conflicts(self):
        installer.install(self.game, self.plan())
        for rel in ("portal2.sh.old", "bin/vbsp_osx.old", "bin/vrad_osx", "portal2/bin/osx64/client.dylib"):
            with self.subTest(path=rel):
                path = self.game / rel
                before = path.read_bytes()
                path.write_bytes(b"edited")
                with self.assertRaises(ValueError):
                    self.plan(restore=True)
                self.assertEqual(path.read_bytes(), b"edited")
                path.write_bytes(before)
        old = self.game / "bin/vbsp_osx.old"
        old.unlink()
        with self.assertRaises(ValueError):
            self.plan(restore=True)
        old.symlink_to(self.game / "portal2_osx.old")
        with self.assertRaises(ValueError):
            self.plan(restore=True)

    def test_install_refuses_conflicting_backup_and_bad_tool(self):
        old = self.game / "portal2.sh.old"
        write(old, b"bin/osx32 other launch options")
        before = snapshot(self.game)
        with self.assertRaisesRegex(ValueError, "Conflicting backup"):
            self.plan()
        self.assertEqual(snapshot(self.game), before)
        old.unlink()
        tool = self.build / "bin/vrad_osx"
        tool.chmod(0o644)
        with self.assertRaisesRegex(ValueError, "Not executable"):
            self.plan()
        write(tool, b"i386 tool")
        with self.assertRaisesRegex(ValueError, "Missing arm64"):
            self.plan()

    def test_restore_failure(self):
        installer.install(self.game, self.plan())
        before = snapshot(self.game)
        replace = Path.replace

        def fail_once(src, dst):
            if src.suffix == ".new" and dst.name == "portal2.sh":
                raise OSError("forced rename failure")
            return replace(src, dst)

        with patch.object(Path, "replace", fail_once), self.assertRaises(OSError):
            installer.install(self.game, self.plan(restore=True))
        self.assertEqual(snapshot(self.game), before)

    def test_legacy_restore(self):
        stock = snapshot(self.game)
        installer.install(self.game, self.plan())
        (self.game / installer.RECEIPT).unlink()
        installer.install(self.game, self.plan(restore=True))
        restored = snapshot(self.game)
        for path, state in stock.items():
            self.assertEqual(restored[path], state)
        self.assertTrue((self.game / "bin/vvis_osx").exists())
        self.assertFalse(self.plan(restore=True))

    def test_preserve_preexisting_file_and_refuse_foreign_receipt(self):
        write(self.game / "bin/vvis_osx", b"arm64 tool")
        installer.install(self.game, self.plan())
        installer.install(self.game, self.plan(restore=True))
        self.assertEqual((self.game / "bin/vvis_osx").read_bytes(), b"arm64 tool")
        write(self.game / installer.RECEIPT, b'{"../other": ["x", null]}')
        with self.assertRaises(ValueError):
            self.plan(restore=True)


if __name__ == "__main__":
    unittest.main()
