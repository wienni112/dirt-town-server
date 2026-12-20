import argparse
import contextlib
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import workshop_sync as w


def make_mod(path, contents="name = 'test'\n"):
    path.mkdir(parents=True, exist_ok=True)
    (path / "mod.toml").write_text(contents, encoding="utf-8")


class WorkshopTests(unittest.TestCase):
    def test_ids(self):
        self.assertEqual(w.item_ids("123, 123,456"), ["123", "456"])
        for invalid in ("", "../123", "1;quit", "0", "18446744073709551616"):
            with self.assertRaises(ValueError):
                w.item_ids(invalid)

    def test_native_target(self):
        self.assertEqual(w.native_mods(Path("game"), "85568392937193101"),
                         Path("game/serverdata-native/Dirt Town/17153677/mods"))
        with self.assertRaises(ValueError):
            w.native_mods(Path("game"), "90300306342768648")

    def test_sync_and_backup(self):
        with tempfile.TemporaryDirectory() as td, contextlib.redirect_stdout(io.StringIO()):
            root = Path(td)
            source, target, backups = (root / n for n in ("cache", "mods", "backups"))
            make_mod(source / "123")
            make_mod(target / "456", "name = 'manual'\n")
            w.sync_mods(source, target, backups, ["123"])
            w.sync_mods(source, target, backups, ["123"])
            self.assertEqual(list(backups.iterdir()), [])
            make_mod(source / "123", "name = 'new'\n")
            w.sync_mods(source, target, backups, ["123"])
            self.assertIn("new", (target / "123/mod.toml").read_text())
            self.assertIn("manual", (target / "456/mod.toml").read_text())
            self.assertEqual(len(list(backups.iterdir())), 1)
            self.assertIn("test", (next(backups.iterdir()) / "mod.toml").read_text())
            with self.assertRaises(ValueError):
                w.sync_mods(source, target, backups, ["123", "789"])

    def test_download_confirmation_required(self):
        with tempfile.TemporaryDirectory() as td, contextlib.redirect_stdout(io.StringIO()):
            root = Path(td)
            steamcmd = root / "steamcmd.sh"
            steamcmd.touch()
            source = root / "steamapps/workshop/content/5275590/123"
            make_mod(source)
            args = argparse.Namespace(steamcmd=str(steamcmd), account="testaccount",
                                      ids=["123"], content_dir=None, output=str(root / "export"))
            with patch.object(w.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, "ERROR! Download failed")):
                with self.assertRaises(ValueError):
                    w.download(args)
            self.assertFalse((root / "export").exists())
            with patch.object(w.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, "Success. Downloaded item 123")) as call:
                w.download(args)
                self.assertIn("+workshop_download_item", call.call_args.args[0])
                self.assertTrue((root / "export/123/mod.toml").exists())


if __name__ == "__main__":
    unittest.main()
