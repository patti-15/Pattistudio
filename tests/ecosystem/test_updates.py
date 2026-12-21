"""Offline update tests. No setup or real editor is started."""
import hashlib
import io
import os
from pathlib import Path
import sys
import tempfile
import threading
from types import SimpleNamespace
import unittest
from unittest.mock import patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import shared
import updates
from PySide6.QtTest import QTest
from PySide6.QtWidgets import QApplication, QWidget


def metadata(tag, complete=True):
    name = "Pattistudio-" + tag[1:] + "-Setup.exe"
    assets = [{"name": name, "size": 4}]
    if complete:
        assets.append({"name": name + ".sha256"})
    return dict(tag_name=tag, assets=assets, body="## What's new\nSuite update")


class Updates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cache = self.root / "cache"
        self.cache.mkdir()
        for obj, name, value in ((shared, "ROOT", self.root / "PattiCreative"),
                                 (shared, "FROZEN", True), (updates, "CACHE", self.cache)):
            mock = patch.object(obj, name, value)
            mock.start()
            self.addCleanup(mock.stop)
        shared.ROOT.mkdir()
        (self.root / "version.txt").write_text("\ufeff0.1.503", encoding="utf8")
        (self.root / "unins000.exe").touch()
        self.release = updates.newest((0,), lambda _: metadata("v0.1.504"))
        self.hub = QWidget()
        self.u = updates.Updater(self.hub)
        self.u.current = updates.installed_version()
        self.addCleanup(self.hub.deleteLater)

    def test_versions_and_sources(self):
        self.assertEqual(self.u.current, (0, 1, 503))
        self.assertIsNone(updates.parse_version("26.12.09-dev"))
        self.assertIsNone(updates.parse_version(""))
        self.assertEqual(updates.parse_version("v0.1.504"), (0, 1, 504))
        def fetch(source):
            if source == "down":
                raise OSError("offline")
            return metadata("v0.1.505", False) if source == "partial" else metadata("v0.1.504")
        sources = ("down", "partial", "live")
        self.assertEqual(updates.newest(self.u.current, fetch, sources).version, (0,1,504))
        self.assertIsNone(updates.newest((0,1,504), fetch, sources))
        self.assertRaises(OSError, updates.newest, (0,), fetch, ("down",))

    def test_download_and_cancel(self):
        flag = threading.Event()
        def run(content):
            checksum = hashlib.sha256(b"test").hexdigest() + "  " + self.release.filename
            return updates.download(self.release, self.cache, lambda *_: None, flag,
                                    lambda url: io.BytesIO(checksum.encode() if url.endswith(".sha256") else content))
        for bad in (b"bad", b"fake", b"toolong"):
            self.assertRaises(ValueError, run, bad)
        flag.set()
        self.assertRaises(InterruptedError, run, b"test")
        self.assertFalse(list(self.cache.iterdir()))
        flag.clear()
        path, _ = run(b"test")
        self.assertEqual(path.read_bytes(), b"test")

    def test_only_same_install_blocks(self):
        paths = [self.root / "bin" / "melt.exe", shared.ROOT / "Pattimage.exe",
                 self.root.parent / "unrelated" / "melt.exe", shared.ROOT / "PattiHub.exe"]
        procs = [SimpleNamespace(info={"exe":str(p), "name":p.name,
                 "pid":os.getpid() if i == 3 else i}) for i,p in enumerate(paths)]
        self.assertCountEqual(updates.busy_programs(self.root, procs), ["melt.exe", "Pattimage.exe"])

    def test_check_is_quiet_and_manual_check_shows_status(self):
        self.hub.show()
        with patch.object(updates, "newest", return_value=None) as newest:
            for manual in (False, True):
                self.u.check(manual)
                for _ in range(100):
                    QTest.qWait(10)
                    if self.u.state == "idle":
                        break
                self.assertEqual(self.u.dialog.isVisible(), manual)
            self.assertEqual(newest.call_count, 2)
        self.u.dialog.reject()

    def test_update_shows_hub_and_waits_for_render(self):
        def transfer(release, folder, report, cancel):
            path = folder / release.filename
            path.write_bytes(b"test")
            report(4,4)
            return path, hashlib.sha256(b"test").hexdigest()

        with patch.object(updates, "download", transfer), patch.object(shared, "launch") as launch, \
                patch.object(updates, "busy_programs", return_value=["melt.exe"]) as busy, \
                patch.object(updates, "start_setup") as start, patch.object(QApplication, "quit"):
            self.u.offer(self.release, "")
            self.assertFalse(self.hub.isVisible())
            self.assertTrue(self.u.dialog.isVisible())
            self.u.primary.click()
            for _ in range(100):
                QTest.qWait(10)
                if self.u.state == "waiting":
                    break
            self.assertTrue(self.hub.isVisible())
            self.assertIn("melt.exe", self.u.message.text())
            start.assert_not_called()
            launch.assert_not_called()
            busy.return_value = []
            self.u.install_when_idle()
            start.assert_called_once_with(self.cache / self.release.filename)

    def test_later_or_changed_file_does_not_install(self):
        self.hub.show()
        with patch.object(updates, "start_setup") as start, patch.object(updates, "busy_programs", return_value=[]):
            for cancel in (True, False):
                self.u.offer(self.release, "")
                path = self.cache / self.release.filename
                path.write_bytes(b"oops")
                self.u.state = "waiting"
                self.u.result = (path, hashlib.sha256(b"test").hexdigest())
                if cancel:
                    self.u.dialog.reject()
                self.u.install_when_idle()
                self.assertFalse(path.exists())
                self.assertEqual(self.u.state, "idle")
            start.assert_not_called()

    def test_installer_flags(self):
        with patch.object(updates.subprocess, "Popen") as popen:
            updates.start_setup(self.cache / self.release.filename)
            args = popen.call_args.args[0]
            for flag in ("/NOCLOSEAPPLICATIONS", "/NORESTART", "/RELAUNCH"):
                self.assertIn(flag, args)

    def test_sibling_only_calls_hub(self):
        (shared.ROOT / "PattiHub.exe").touch()
        with patch.object(shared, "launch") as launch:
            shared.request_hub_check(self.hub)
            QTest.qWait(1800)
            launch.assert_called_once_with(self.hub, "PattiHub", "--check-updates")


if __name__ == "__main__":
    unittest.main(verbosity=2)
