"""Amplification counter. Run python tests/ecosystem/test_amplify.py."""

import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import numpy as np
import shiboken6
from mlt_melt import find_melt
from pattimage.amplify import Event, compute, export_counter, parse_time
from pattimage.dialogs import Amplification
from PIL import Image
from PySide6.QtWidgets import QApplication


class Amplify(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def events(self):
        return [Event(2, True, 1500, 2), Event(2.05, True, 1500, 2),  # seen twice
                Event(4, False, 1500, 2), Event(6, True, 2000, 3, level=9),
                Event(8, True, 3000, 4), Event(9, False, 100, 1, level=10)]

    def test_counts(self):
        states = compute(self.events(), start_level=7, fps=30)
        last = states[-1]
        self.assertEqual((last.attempts, last.successes, last.failures), (5, 3, 2))
        self.assertEqual((last.gold, last.signs, last.level), (8100, 12, 10))
        self.assertEqual([s.level for s in states], [7, 8, 8, 9, 10, 10])
        self.assertEqual([s.celebrate for s in states].count(True), 1)
        self.assertEqual(parse_time("1:05.5"), 65.5)
        self.assertEqual(parse_time("0:01:05"), 65)
        with self.assertRaises(ValueError):
            parse_time("1:-2")

    def test_overlay_timing(self):
        states = compute(self.events(), start_level=7, fps=30)
        path = export_counter(states, self.root / "amp", (1280, 720), 30, seconds=12)
        root = ET.parse(path).getroot()
        counter = root.find("playlist[@id='counter']")
        lengths = [int(e.get("out")) + 1 for e in counter.findall("entry")]
        self.assertEqual(sum(lengths), 12 * 30)  # the counter is always on screen
        self.assertEqual(lengths[:3], [60, 60, 60])  # 0-2 s, 2-4 s, 4-6 s
        party = root.find("playlist[@id='party']")
        self.assertEqual(int(party.find("blank").get("length")), 8 * 30)
        melt = find_melt()
        if not melt:
            return
        out = self.root / "amp" / "frame.png"
        cmd = [melt, "-silent", str(path), "in=100", "out=100", "-consumer",
               f"avformat:{out}"]
        if sys.platform.startswith("linux") and shutil.which("xvfb-run"):
            cmd = ["xvfb-run", "-a", *cmd]
        subprocess.run(cmd, check=True, timeout=120, capture_output=True)
        frame = np.asarray(Image.open(out).convert("RGB"))
        self.assertGreater(frame[30:150, 30:300].std(), 10)  # the panel is drawn

    def test_dialog(self):
        dlg = Amplification(None)
        dlg.add_event("0:02", True, 1500, 2)
        dlg.add_event("0:04", False, 1500, 2, 5)
        events = dlg.events()
        self.assertEqual([e.seconds for e in events], [2, 4])
        self.assertEqual(events[1].level, 5)
        self.assertEqual(dlg.video_size(), (1920, 1080))
        # Delete the dialog while Qt is still up (a dialog left for interpreter
        # shutdown can crash after the tests have passed).
        shiboken6.delete(dlg)


if __name__ == "__main__":
    unittest.main(verbosity=2)
