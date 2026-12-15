"""Animate a thumbnail into an editable Patti'studio scene.

Run python tests/ecosystem/test_motion.py from the repository root. With melt on
PATH (or MELT=<path>) it also renders the scene and compares the last frame
with Pattimage's own render.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import numpy as np
from pattimage.engine import STYLES, Document, Layer
from pattimage.motion import export_scene, plan
from PIL import Image
from PySide6.QtGui import QGuiApplication


def scene_doc():
    bg = Image.new("RGBA", (1280, 720), (20, 30, 60, 255))
    hero = Image.new("RGBA", (300, 400), (220, 180, 140, 255))
    card = Image.new("RGBA", (200, 260), (90, 200, 120, 255))
    return Document((1280, 720), [
        Layer("Background", bg),
        Layer("Left hero", hero, x=60, y=200),
        Layer("Right hero", hero, x=920, y=200),
        Layer("Card", card, x=540, y=300,
              effects={"Stroke": dict(STYLES["Stroke"], size=4)}),
        Layer("VS", text="VS", size=180, y=40, x=520),
        Layer("Title", text="TOURNAMENT", size=60, y=620, x=400),
        Layer("Hidden", card, visible=False),
    ])


class Motion(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QGuiApplication.instance() or QGuiApplication([])
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_plan_kinds(self):
        kinds = {m.name: m.kind for m in plan(scene_doc())}
        self.assertEqual(kinds, {"Background": "background", "Left hero": "left",
                                 "Right hero": "right", "Card": "center", "VS": "pop",
                                 "Title": "text"})

    def test_scene_is_editable_layers(self):
        doc = scene_doc()
        path = export_scene(doc, self.root / "scene", "Test", fps=30, seconds=3)
        root = ET.parse(path).getroot()
        tractor = root.find("tractor")
        tracks = tractor.findall("track")
        self.assertEqual(len(tracks), 1 + 6)  # black + every visible layer
        self.assertEqual(len(tractor.findall("transition")), 6)
        for producer in root.findall("producer")[1:]:
            png = producer.find("property[@name='resource']").text
            self.assertTrue((path.parent / png).is_file(), png)
            f = producer.find("filter")
            self.assertEqual((f.get("in"), f.get("out")), ("0", "89"))
            props = {p.get("name"): p.text for p in f.findall("property")}
            self.assertEqual(props["shotcut:filter"], "affineSizePosition")
            self.assertEqual(props["transition.b_alpha"], "0")
            self.assertIn("=", props["transition.rect"])
        # Layers keep their styles: the card PNG has the stroke around it.
        card = Image.open(path.parent / "03 Card.png")
        self.assertGreater(card.width, 200)

    def test_render_matches_thumbnail(self):
        melt = os.environ.get("MELT") or shutil.which("melt")
        if melt and not os.environ.get("MELT"):
            # Another program can be called melt (WiX Toolset has melt.exe).
            try:
                probe = subprocess.run([melt, "-version"], check=False, capture_output=True,
                                       text=True, timeout=30)
                if "meltytech" not in (probe.stdout + probe.stderr).lower():
                    melt = None
            except (OSError, subprocess.SubprocessError):
                melt = None
        if not melt:
            self.skipTest("MLT melt not found")
        doc = Document((1280, 720), scene_doc().layers[:4])  # no text: fonts differ
        path = export_scene(doc, self.root / "render", "R", fps=30, seconds=2)
        out = self.root / "render" / "last.png"
        cmd = [melt, "-silent", str(path), "in=59", "out=59", "-consumer",
               f"avformat:{out}"]
        if sys.platform.startswith("linux") and shutil.which("xvfb-run"):
            cmd = ["xvfb-run", "-a", *cmd]
        subprocess.run(cmd, check=True, timeout=120, capture_output=True)
        frame = np.asarray(Image.open(out).convert("RGB")).astype(int)
        expected = np.asarray(doc.render().convert("RGB")).astype(int)
        # (Tolerance: melt converts through YUV.) The background has pushed in
        # by 8 %, so compare the moved layers'
        # final positions: the right hero and the card sit where they belong.
        for x, y in ((1070, 400), (640, 430), (210, 400)):
            self.assertLess(np.abs(frame[y, x] - expected[y, x]).max(), 30, (x, y))
        # At frame 0 the heroes are off screen.
        first = self.root / "render" / "first.png"
        cmd[cmd.index("in=59")] = "in=0"
        cmd[cmd.index("out=59")] = "out=0"
        cmd[-1] = f"avformat:{first}"
        subprocess.run(cmd, check=True, timeout=120, capture_output=True)
        start = np.asarray(Image.open(first).convert("RGB")).astype(int)
        self.assertGreater(np.abs(start[400, 210] - expected[400, 210]).max(), 60)


if __name__ == "__main__":
    unittest.main(verbosity=2)
