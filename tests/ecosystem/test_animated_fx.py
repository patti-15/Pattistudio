"""Electric and fire frames and logo animations. Run python tests/ecosystem/test_animated_fx.py."""

import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import numpy as np
import shared
import shiboken6
from Pattimage import Editor
from pattimage import animated_fx as fx
from PIL import Image, ImageDraw
from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication


def subject(size=120):
    im = Image.new("RGBA", (size, size))
    ImageDraw.Draw(im).ellipse((10, 10, size - 10, size - 10), fill=(200, 60, 60, 255))
    return im


def logo_on_black():
    im = Image.new("RGBA", (400, 200), (6, 6, 8, 255))
    d = ImageDraw.Draw(im)
    d.rectangle((120, 60, 280, 140), fill=(60, 230, 40, 255))
    d.rectangle((150, 85, 250, 115), fill=(10, 10, 12, 255))  # dark detail inside the logo
    return im


def alpha(im):
    return np.asarray(im)[..., 3].astype(np.float32) / 255


class Frames(unittest.TestCase):
    def check_frame_effect(self, frames, size):
        self.assertEqual(len(frames), 6)
        w, h = frames[0].size
        self.assertGreater(w, size)
        self.assertGreater(h, size)
        a = alpha(frames[0])
        ring = a.copy()
        # Something visible outside the picture, but not everywhere.
        self.assertGreater((ring > 0.3).mean(), 0.08)
        self.assertLess((ring > 0.3).mean(), 0.9)
        moving = np.abs(np.asarray(frames[0], np.float32) - np.asarray(frames[1], np.float32)).mean()
        self.assertGreater(moving, 1.0)

    def test_electric(self):
        frames = list(fx.electric_frames(subject(), frames=6))
        self.check_frame_effect(frames, 120)
        for color in fx.FRAME_COLORS:
            next(fx.electric_frames(subject(60), frames=2, color=color))

    def test_neon_chase(self):
        frames = list(fx.neon_frames(subject(), frames=6))
        self.check_frame_effect(frames, 120)
        # The bright comet moves round the outline.
        a0, a3 = (np.asarray(f, np.float32)[..., :3].sum(axis=2) for f in (frames[0], frames[1]))
        self.assertNotEqual(np.unravel_index(a0.argmax(), a0.shape), np.unravel_index(a3.argmax(), a3.shape))

    def test_fire_rises_and_wraps(self):
        frames = list(fx.fire_frames(subject(), frames=6))
        self.check_frame_effect(frames, 120)
        a = alpha(frames[0])
        top = a.shape[0] - 120 - 10  # room above the picture for the flames
        self.assertGreater(top, 30)
        self.assertGreater(a[top // 2: top].max(), 0.5)  # flames go up
        # The noise wraps around, so scrolling it one full turn ends where it started.
        noise = fx._periodic_noise(np.random.default_rng(1), 64, 96, (6, 4))
        jump = np.abs(noise[0] - noise[-1]).mean()
        self.assertLess(jump, np.abs(noise[0] - noise[32]).mean())
        for palette in fx.FIRE_PALETTES:
            next(fx.fire_frames(subject(60), frames=2, palette=palette))

    def test_outline_points_outwards(self):
        a = alpha(subject())
        pts, normal = fx.outline(a, 64)
        centre = np.array([60, 60])
        self.assertTrue(((pts - centre) * normal).sum(axis=1).min() > 0)
        with self.assertRaises(ValueError):
            fx.outline(np.zeros((10, 10), np.float32))


class LayerEffects(unittest.TestCase):
    def test_lightning_and_flames_behind_the_layer(self):
        from pattimage.engine import Document, Layer, new_effect, validate

        for kind in ("Lightning", "Flames"):
            layer = Layer("Hero", subject(), x=100, y=100, effects={kind: new_effect(kind)})
            validate(layer)
            image, (x, y) = layer.render(True)
            a = alpha(image)
            self.assertLess(x, 100)
            self.assertGreater((a > 0.3).sum(), (alpha(subject()) > 0.3).sum() * 1.15, kind)
            # The picture itself stays on top, unchanged in the middle.
            mid = np.asarray(image)[100 - y + 60, 100 - x + 60]
            self.assertEqual(tuple(mid[:3]), (200, 60, 60), kind)
            other = Layer("Hero", subject(), effects={kind: dict(new_effect(kind), seed=5)})
            self.assertNotEqual(np.asarray(other.render(True)[0]).tobytes(),
                                np.asarray(Layer("Hero", subject(), effects={kind: new_effect(kind)})
                                           .render(True)[0]).tobytes())
        with tempfile.TemporaryDirectory() as tmp:
            doc = Document((320, 240), (Layer("Hero", subject(), effects={"Flames": new_effect("Flames")}),))
            doc.save(Path(tmp) / "x.pattimage")
            again = Document.load(Path(tmp) / "x.pattimage")
            self.assertEqual(again.layers[0].effects["Flames"]["size"], 60)


    def test_quick_styles(self):
        from pattimage.engine import QUICK_STYLES, Layer, quick_style, validate

        for name in QUICK_STYLES:
            effects = quick_style(name)
            layer = Layer("Title", text="BUFF", size=80, effects=effects, ordered=True)
            validate(layer)
            image, _ = layer.render(True)
            self.assertGreater(alpha(image).sum(), 0, name)
        big = quick_style("Electric", 1440)
        self.assertEqual(big["Stroke"]["size"], quick_style("Electric")["Stroke"]["size"] * 2)

    def test_lightning_round_every_letter(self):
        im = Image.new("RGBA", (300, 120))
        d = ImageDraw.Draw(im)
        for x in (20, 120, 220):
            d.rectangle((x, 30, x + 60, 90), fill=(255, 255, 255, 255))
        rings = fx.outlines(alpha(im), 300)
        self.assertEqual(len(rings), 3)


class Logo(unittest.TestCase):
    def test_prepare_removes_dark_background_only(self):
        keyed = fx.prepare_logo(logo_on_black())
        self.assertLess(abs(keyed.width - 160), 6)
        a = alpha(keyed)
        self.assertGreater(a[keyed.height // 2, 10], 0.9)
        self.assertGreater(a[keyed.height // 2, keyed.width // 2], 0.9)  # dark detail stays
        transparent = subject()
        self.assertEqual(fx.prepare_logo(transparent).size, (101, 101))

    def test_stinger_covers_the_cut(self):
        for style in ("Slide Through", "Punch In", "Glitch", "Neon Reveal", "Fire Burst"):
            frames = list(fx.logo_stinger(logo_on_black(), style, (320, 180), 10, 1.4))
            self.assertEqual(len(frames), 14)
            self.assertLess(alpha(frames[0]).mean(), 0.6, style)
            self.assertGreater((alpha(frames[7]) > 0.95).mean(), 0.95, style)
            self.assertLess(alpha(frames[-1]).mean(), 0.6, style)
        bare = list(fx.logo_stinger(logo_on_black(), "Punch In", (320, 180), 10, 1.4, cover=False))
        self.assertLess(alpha(bare[7]).mean(), 0.5)

    def test_watermark_sits_in_the_corner(self):
        frames = list(fx.logo_stinger(logo_on_black(), "Corner Watermark", (320, 180), 10, 1.0))
        a = alpha(frames[3])
        self.assertGreater(a[:60, 240:].max(), 0.8)
        self.assertEqual(a[90:, :160].max(), 0)


class Editor_(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)
        shared.LOCAL = cls.root / "local"
        cls.logo = cls.root / "logo.png"
        logo_on_black().save(cls.logo)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_menus(self):
        ffmpeg = shutil.which("ffmpeg")
        w = Editor()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        w.add_logo(self.logo)
        self.assertEqual(w.doc.layers[-1].name, "Logo")
        logo = w.doc.layers[-1]
        self.assertGreater(logo.x, w.doc.size[0] // 2)
        out = self.root / "frame.mov"
        result = w.animated_frame("Fire", out, subject(80))
        self.assertTrue(Path(result).exists())
        out = self.root / "logo.mov"
        result = w.logo_animation(out, self.logo, "Glitch")
        self.assertTrue(Path(result).exists())
        self.assertEqual(w.brand_logo(), self.logo)
        if ffmpeg:
            self.assertEqual(result, out)
            self.assertFalse((self.root / "logo frames").exists())
        w.doc.saved = (w.doc.size, w.doc.layers)
        w.close()
        shiboken6.delete(w)


if __name__ == "__main__":
    unittest.main(verbosity=2)
