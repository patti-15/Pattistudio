"""Remove background (auto mask) in Pattimage. Run python tests/ecosystem/test_cutout.py."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import numpy as np
import shiboken6
from Pattimage import Editor
from pattimage.engine import Layer, cutout_mask
from PIL import Image, ImageDraw
from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication


def scene(seed=1):
    """A busy 'arena' background and a 'character' (head, body, sword)."""
    rng = np.random.default_rng(seed)
    w, h = 400, 300
    y = np.linspace(0, 1, h)[:, None, None]
    bg = (np.array([30, 70, 50]) * (1 - y) + np.array([10, 30, 60]) * y)
    bg = np.broadcast_to(bg, (h, w, 3)) + rng.normal(0, 10, (h, w, 3))
    im = Image.fromarray(np.clip(bg, 0, 255).astype("uint8")).convert("RGBA")
    truth = Image.new("L", (w, h))
    for draw, color in ((ImageDraw.Draw(im), None), (ImageDraw.Draw(truth), 255)):
        draw.ellipse((170, 40, 230, 100), fill=color or (230, 190, 150, 255))
        draw.rectangle((160, 100, 240, 230), fill=color or (180, 40, 40, 255))
        draw.polygon([(240, 120), (330, 60), (338, 68), (248, 130)], fill=color or (220, 220, 235, 255))
    return im, np.asarray(truth) > 127


class Cutout(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def iou(self, mask, truth):
        m = np.asarray(mask) > 127
        return (m & truth).sum() / (m | truth).sum()

    def test_cutout_finds_character(self):
        image, truth = scene()
        mask = cutout_mask(image)
        self.assertEqual(mask.size, image.size)
        self.assertGreater(self.iou(mask, truth), 0.8)
        # A selection around the character works too, and nothing outside
        # the selection is kept.
        hint = Image.new("L", image.size)
        ImageDraw.Draw(hint).rectangle((140, 30, 350, 245), fill=255)
        mask = cutout_mask(image, hint)
        self.assertGreater(self.iou(mask, truth), 0.85)
        self.assertEqual(np.asarray(mask)[:, :130].max(), 0)

    def test_errors(self):
        with self.assertRaises(ValueError):
            cutout_mask(Image.new("RGBA", (4, 4)))
        image, _ = scene()
        with self.assertRaises(ValueError):
            cutout_mask(image, Image.new("L", image.size))  # empty selection

    def test_editor_sets_a_mask(self):
        image, truth = scene()
        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        w.add(Layer("Hero", image, x=20, y=10))
        w.remove_background()
        layer = w.doc.layer
        self.assertIsNotNone(layer.mask)
        self.assertTrue(layer.masked)
        self.assertIs(layer.image, image)  # the picture itself is untouched
        self.assertGreater(self.iou(layer.mask, truth), 0.8)
        w.history()
        self.assertIsNone(w.doc.layer.mask)
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()
        shiboken6.delete(w)


if __name__ == "__main__":
    unittest.main(verbosity=2)
