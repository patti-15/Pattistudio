"""Empatti thumbnail templates and Replace image.

Run python tests/ecosystem/test_templates.py from the repository root.
"""

import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "apps"))
import numpy as np
import shared
import shiboken6
from Pattimage import Editor
from pattimage.dialogs import TemplateGallery
from pattimage.engine import Document, thumbnail_preview, validate
from PIL import Image
from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication, QFileDialog

TEMPLATES = ROOT / "apps" / "templates"
EXPECTED = {"How Good Is It", "Tournament VS", "Amplification", "Buff and Nerf",
            "Bookless Tournament", "Class Rating", "Strongest Class", "New Update",
            "Equipment Showcase", "Tournament Final", "Best Build",
            "Class Comparison", "Book Showcase", "Solo Dungeon", "Arena Highlights",
            "Worst Class", "1v1 Tournament", "Amplification Before After"}


class Templates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        if not any(TEMPLATES.glob("*.pattimage")):
            # Generated at packaging time; build them for a source checkout.
            import runpy

            runpy.run_path(str(ROOT / "scripts/elements/make_thumbnail_templates.py"),
                           run_name="__main__")
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)
        shared.LOCAL = cls.root

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_templates_are_editable_layers(self):
        names = {p.stem for p in TEMPLATES.glob("*.pattimage")}
        self.assertEqual(names, EXPECTED)
        for path in TEMPLATES.glob("*.pattimage"):
            doc = Document.load(path)
            self.assertEqual(tuple(doc.size), (1280, 720), path.name)
            for layer in doc.layers:
                validate(layer)
            texts = [lay for lay in doc.layers if lay.image is None]
            boxes = [lay for lay in doc.layers if "(drop" in lay.name]
            self.assertTrue(texts, path.name)  # titles stay editable text
            self.assertTrue(boxes, path.name)  # placeholders to replace
            out = doc.render()
            self.assertEqual(out.size, (1280, 720))
            self.assertGreater(np.asarray(out)[..., :3].std(), 10, path.name)

    def test_open_builtin_and_replace_keeps_box(self):
        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        w.show()
        w.builtin_template("Tournament VS")
        gallery = TemplateGallery(w, TEMPLATES)
        self.assertEqual(gallery.list.count(), len(EXPECTED))
        self.assertTrue(gallery.path().is_file())
        shiboken6.delete(gallery)
        self.assertIsNone(w.path)
        index = next(i for i, lay in enumerate(w.doc.layers) if lay.name.startswith("Player 1"))
        w.doc.index = index
        before = w.doc.layer
        self.assertTrue(before.name.startswith("Player 1"))
        wide = self.root / "wide.png"
        Image.new("RGBA", (800, 200), (200, 30, 30, 255)).save(wide)
        with patch.object(QFileDialog, "getOpenFileName", return_value=(str(wide), "")):
            w.replace_image()
        after = w.doc.layer
        box_w, box_h = before.image.size
        self.assertEqual((after.width, after.height), (box_w, round(200 * box_w / 800)))
        self.assertEqual(after.x, before.x)
        self.assertEqual(after.y, before.y + (box_h - after.height) // 2)
        self.assertEqual(after.effects, before.effects)  # the glow stays
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()

    def test_long_turkish_names_fit(self):
        from pattimage.engine import Layer

        name = "İĞŞÜÖÇ ığşüöç Çılgın Şövalye Empatti Warspear"
        free = Layer("n", text=name, size=44)
        fitted = Layer("n", text=name, size=44, fit_width=320)
        validate(fitted)
        self.assertGreater(free.source().width, 320)
        image = fitted.source()
        self.assertLessEqual(image.width, 320 + 44)  # text + the layer margin
        self.assertGreater(np.asarray(image)[..., 3].max(), 0)
        short = Layer("n", text="Fext", size=44, fit_width=320)
        self.assertEqual(short.source().size, Layer("n", text="Fext", size=44).source().size)

    def test_word_colors(self):
        from pattimage.engine import Layer, format_word_colors, parse_word_colors

        colors = parse_word_colors(" buff=#24ed93 , NERF=#ef443a ")
        self.assertEqual(colors, {"buff": "#24ed93", "NERF": "#ef443a"})
        self.assertEqual(parse_word_colors(format_word_colors(colors)), colors)
        for bad in ("BUFF", "BUFF=notacolor", "TWO WORDS=#ffffff"):
            with self.assertRaises(ValueError):
                parse_word_colors(bad)
        plain = Layer("t", text="BUFF and NERF!", size=60, color="#ffffff")
        tinted = Layer("t", text="BUFF and NERF!", size=60, color="#ffffff",
                       word_colors=colors)
        validate(tinted)
        a = np.asarray(plain.source()).astype(int)
        b = np.asarray(tinted.source()).astype(int)
        self.assertEqual(a.shape, b.shape)  # same layout, only colors differ
        # Hinting may move a glyph edge by a fraction of a pixel on some systems.
        self.assertLess((np.abs(a[..., 3] - b[..., 3]) > 64).mean(), 0.01)
        solid = b[..., 3] == 255
        left, right = b[:, : b.shape[1] // 3], b[:, 2 * b.shape[1] // 3 :]
        green = (left[..., 1] > 200) & (left[..., 0] < 80) & (left[..., 3] == 255)
        red = (right[..., 0] > 200) & (right[..., 1] < 100) & (right[..., 3] == 255)
        self.assertGreater(green.sum(), 50)  # "BUFF" (lower case key matches)
        self.assertGreater(red.sum(), 50)  # "NERF!" (punctuation ignored)
        middle = b[:, b.shape[1] // 2][solid[:, b.shape[1] // 2]]
        self.assertTrue((middle[:, :3] > 240).all())  # "and" stays white
        # Saved and loaded with the document.
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "w.pattimage"
            Document((400, 200), [tinted]).save(path)
            self.assertEqual(Document.load(path).layers[0].word_colors, colors)

    def test_perspective_text(self):
        from pattimage.engine import Layer

        flat = Layer("t", text="VICTORY", size=80, color="#ffffff")
        far = Layer("t", text="VICTORY", size=80, color="#ffffff", perspective=50)
        validate(far)
        a = np.asarray(flat.render(False)[0])[..., 3]
        b = np.asarray(far.render(False)[0])[..., 3]
        self.assertEqual(a.shape, b.shape)

        def height(col):
            rows = np.nonzero(col > 128)[0]
            return rows.max() - rows.min() if len(rows) else 0

        w = b.shape[1]
        left = max(height(b[:, x]) for x in range(w // 3))
        right = max(height(b[:, x]) for x in range(2 * w // 3, w))
        self.assertLess(right, left * 0.8)  # the right side recedes
        floor = np.asarray(Layer("t", text="VICTORY", size=80, tilt=60).render(False)[0])[..., 3]
        top, bottom = np.nonzero(floor[floor.shape[0] // 4] > 128)[0], np.nonzero(
            floor[3 * floor.shape[0] // 4] > 128)[0]
        self.assertLess(top.max() - top.min(), bottom.max() - bottom.min())
        with self.assertRaises(ValueError):
            validate(Layer("t", text="x", perspective=90))

    def test_versus_fields(self):
        from pattimage.dialogs import Form
        from pattimage.generators import VERSUS_FIELDS, fill_texts

        doc = Document.load(TEMPLATES / "Tournament VS.pattimage")
        texts = {layer.text for layer in doc.layers if layer.image is None}
        for _label, old in VERSUS_FIELDS:
            self.assertIn(old, texts)  # every field still exists in the template
        values = {"PLAYER 1": "EMPATTI", "EPISODE 1": "GRAND FINAL",
                  "BLADE DANCER · 7 BOOKS": "RANGER · 9 BOOKS"}
        layers = fill_texts(doc.layers, values, 1280)
        by_text = {layer.text: layer for layer in layers if layer.image is None}
        self.assertIn("EMPATTI", by_text)
        self.assertIn("RANGER · 9 BOOKS", by_text)
        old = next(layer for layer in doc.layers if layer.text == "EPISODE 1")
        new = by_text["GRAND FINAL"]
        self.assertEqual(old.y, new.y)
        w = new.render(False)[0].width
        self.assertLessEqual(abs(new.x + w / 2 - 640), 2)  # still centered
        p1 = next(layer for layer in doc.layers if layer.text == "PLAYER 1")
        self.assertEqual(by_text["EMPATTI"].x, p1.x)  # left-aligned names stay put
        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        with patch.object(Form, "exec", return_value=1):
            w.new_versus()
        self.assertTrue(any(layer.text == "PLAYER 2" for layer in w.doc.layers))
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()

    def test_background_pack(self):
        from pattimage.backgrounds import PACK, make
        from pattimage.engine import Layer

        self.assertEqual(len(PACK), 10)
        means = set()
        for name in PACK:
            image = make(name, (320, 180))
            self.assertEqual((image.size, image.mode), ((320, 180), "RGBA"))
            a = np.asarray(image).astype(int)
            self.assertTrue((a[..., 3] == 255).all(), name)
            self.assertGreater(a[..., :3].std(), 3, name)  # not a flat color
            means.add(tuple(a[..., :3].mean((0, 1)).round()))
        self.assertEqual(len(means), 10)  # all different
        with self.assertRaises(ValueError):
            make("Pink Unicorn")
        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        w.add(Layer("Title", text="HELLO", size=40))
        w.add_background("Blue Ice")
        self.assertEqual(w.doc.layers[0].name, "Background: Blue Ice")
        self.assertEqual(w.doc.layers[0].image.size, w.doc.size)
        self.assertEqual(w.doc.layers[1].text, "HELLO")  # stays on top
        w.history()
        self.assertEqual(w.doc.layers[0].text, "HELLO")
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()

    def test_linked_copies(self):
        from pattimage.engine import Layer

        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        w.show()
        w.add(Layer("Name", text="PLAYER 1", size=40, x=20, y=30))
        w.duplicate_linked()
        copy = w.doc.layer
        self.assertTrue(copy.link)
        self.assertEqual(copy.link, w.doc.layers[w.doc.index - 1].link)
        w.change(x=600)  # place is each copy's own
        w.change(text="EMPATTI", color="#ffd400")  # text and style are shared
        first = w.doc.layers[w.doc.index - 1]
        self.assertEqual((first.text, first.color, first.x), ("EMPATTI", "#ffd400", 20))
        self.assertEqual(w.doc.layer.x, 600)
        self.assertEqual(w.doc.linked(first), 1)
        w.duplicate()  # a plain duplicate is independent
        self.assertEqual(w.doc.layer.link, "")
        w.doc.index -= 1
        w.unlink()
        w.change(text="SOLO")
        self.assertEqual(w.doc.layers[w.doc.index - 1].text, "EMPATTI")
        w.history()
        w.history()  # undo the edit and the unlink
        self.assertTrue(w.doc.layer.link)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "l.pattimage"
            w.doc.save(path)
            self.assertEqual(sum(1 for lay in Document.load(path).layers if lay.link), 2)
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()

    def test_mobile_preview_badge_and_export(self):
        white = Image.new("RGBA", (1280, 720), (255, 255, 255, 255))
        for width, height in ((320, 180), (160, 90)):
            plain = thumbnail_preview(white, width, "", False)
            self.assertEqual(plain.size, (width, height))
            badged = np.asarray(thumbnail_preview(white, width, "12:34", True))
            # The badge darkens the bottom-right corner, the safe-area line is
            # drawn 5 % in; the top-left stays white.
            self.assertLess(badged[height - 6, width - 8, :3].mean(), 120)
            self.assertEqual(tuple(badged[2, 2, :3]), (255, 255, 255))
        # Exports never contain the badge or guides.
        doc = Document((1280, 720), [])
        path = self.root / "plain.png"
        doc.export(path, transparent=False)
        corner = np.asarray(Image.open(path).convert("RGB"))[-20:, -60:]
        self.assertTrue((corner == 255).all())


if __name__ == "__main__":
    unittest.main(verbosity=2)
