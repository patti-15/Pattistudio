"""Offline checks. Does not touch the user's settings or download folder."""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import PattiConvertor as ui
import conversion as c
from PySide6.QtTest import QTest


class ConversionTests(unittest.TestCase):
    def test_sidebar(self):
        import PattiHub
        app = ui.QApplication.instance() or ui.QApplication([])
        with tempfile.TemporaryDirectory() as folder, patch.object(PattiHub.shared, "LOCAL", Path(folder)):
            hub = PattiHub.Hub()
            with patch.object(PattiHub, "launch") as launch:
                buttons = [b for b in hub.sidebar.findChildren(ui.QPushButton) if "PattiConvertor" in b.text()]
                self.assertEqual(len(buttons), 1)
                buttons[0].click()
                launch.assert_called_once_with(hub, "PattiConvertor")
            hub.deleteLater()
            app.processEvents()

    def test_single_video(self):
        for url in ("youtu.be/aqz-KE-bpKQ?t=8", "youtube.com/shorts/aqz-KE-bpKQ",
                    "music.youtube.com/watch?v=aqz-KE-bpKQ&list=abc"):
            self.assertEqual(c.canonical(url), "https://www.youtube.com/watch?v=aqz-KE-bpKQ")
        for url in ("youtube.com.evil.example/watch?v=aqz-KE-bpKQ", "file:///tmp", "youtube.com/playlist?list=x"):
            self.assertRaises(ValueError, c.canonical, url)

    def test_streams(self):
        v = dict(protocol="https", width=720, height=1280, ext="mp4", acodec="none", vcodec="avc1", format_id="1")
        a = dict(protocol="https", ext="m4a", acodec="aac", vcodec="none", format_id="2")
        data = dict(formats=[v, a, dict(v, has_drm=True, width=1080)])
        self.assertEqual(c.selection(data, 720), "1+2")
        self.assertRaises(ValueError, c.selection, data, 1080)
        self.assertEqual(c.streams(dict(formats=[v])), ({}, []))
        self.assertEqual(c.selection(dict(formats=[dict(v, acodec="aac")]), 720), "1")

    def test_keep_existing(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder)
            (base / "Test.mp4").write_bytes(b"old")
            output = base / "media.mp4"
            output.write_bytes(b"new")
            self.assertEqual(c.publish(output, base, "Test").name, "Test (2).mp4")
            self.assertEqual((base / "Test.mp4").read_bytes(), b"old")

    def test_queue(self):
        app = ui.QApplication.instance() or ui.QApplication([])
        with tempfile.TemporaryDirectory() as folder:
            settings = ui.QSettings(folder + "/test.ini", ui.QSettings.IniFormat)
            with patch.object(ui, "QSettings", return_value=settings):
                w = ui.Converter()
            w.url.setText("https://youtu.be/aqz-KE-bpKQ")
            w.info = ("Sample", 99, {1080: 60, 360: 30})
            w.qualities()
            self.assertEqual(w.fps.text(), "60 FPS")
            w.toggle()
            w.enqueue()
            w.types.button(1).click()
            w.enqueue()
            w.enqueue()
            w.remove(w.jobs[-1])
            self.assertEqual([job["q"] for job in w.jobs], [1080, 192])
            def fake(url, req, progress, check):
                check()
                progress("Test", 50)
                path = Path(folder) / ("sample." + req[1])
                path.write_bytes(b"sample")
                return path
            with patch.object(c, "run", fake):
                w.toggle()
                for _ in range(100):
                    QTest.qWait(10)
                    if not w.worker:
                        break
            self.assertEqual(len(w.history), 2)
            def wait_for_cancel(url, req, progress, check):
                for _ in range(100):
                    ui.QThread.msleep(5)
                    check()
                raise AssertionError("Cancellation did not reach worker")
            with patch.object(c, "run", wait_for_cancel):
                w.enqueue()
                w.remove(w.jobs[-1])
                for _ in range(100):
                    QTest.qWait(10)
                    if not w.worker:
                        break
                self.assertEqual(w.jobs[-1]["status"], "Cancelled")
                self.assertEqual(len(w.history), 2)
            w.clear()
            self.assertEqual(w.jobs, [])
            w.clear_history()
            self.assertTrue((Path(folder) / "sample.mp3").exists())
            w.close()
            app.processEvents()


if __name__ == "__main__":
    unittest.main()
