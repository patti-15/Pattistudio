"""Pattimage effect stack and pixel scaling checks from the Empatti brief.

Run python tests/ecosystem/test_effect_stack.py from the repository root.
Acceptance 1: a 32 x 32 icon scaled 8x with Nearest Neighbor keeps every
source pixel as a flat 8 x 8 block, while a portrait in the same document
scales smoothly. Acceptance 2: two glows and a stroke on a transparent
character follow its alpha edge (not its box), and the PNG keeps alpha and
the effect order.
"""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import numpy as np
from pattimage.engine import (
    GLOW_PRESETS,
    STYLES,
    Document,
    Layer,
    complete_effect,
    effect_order,
    glow_preset,
    validate,
)
from PIL import Image, ImageDraw
from PySide6.QtGui import QGuiApplication


def icon():
    rng = np.random.default_rng(7)
    data = rng.integers(0, 256, (32, 32, 4), dtype=np.uint8)
    data[..., 3] = 255
    return Image.fromarray(data, "RGBA")


def character():
    # A transparent "character": a disc with a thin arm, far from its box corners.
    im = Image.new("RGBA", (200, 200))
    d = ImageDraw.Draw(im)
    d.ellipse((50, 50, 150, 150), fill=(220, 180, 140, 255))
    d.rectangle((140, 95, 190, 105), fill=(220, 180, 140, 255))
    return im


def glow(color, size, opacity=90, spread=0):
    fx = dict(STYLES["Outer Glow"])
    fx.update(color=color, size=size, opacity=opacity, spread=spread)
    return fx


class EffectStack(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QGuiApplication.instance() or QGuiApplication([])
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_nearest_neighbor_blocks_and_smooth_portrait(self):
        src = icon()
        pixel = Layer("Icon", src, width=256, height=256, pixel=True)
        portrait = Layer("Portrait", src, x=300, width=256, height=256)
        doc = Document((600, 300), [pixel, portrait])
        out = np.asarray(doc.render())
        blocks = out[:256, :256]
        expected = np.repeat(np.repeat(np.asarray(src), 8, 0), 8, 1)
        self.assertTrue(np.array_equal(blocks, expected))
        smooth = out[:256, 300:556]
        # Smooth scaling creates in-between colors inside the 8 x 8 cells.
        self.assertFalse(np.array_equal(smooth, expected))
        path = self.root / "pixels.png"
        doc.export(path)
        again = np.asarray(Image.open(path).convert("RGBA"))[:256, :256]
        self.assertTrue(np.array_equal(again, expected))

    def test_two_glows_and_stroke_follow_alpha(self):
        effects = {
            # Later entries draw over earlier ones: the wide soft glow goes
            # first, the tight strong one on top of it.
            "Outer Glow #2": glow("#c400ff", 30, 70),  # wide and soft
            "Outer Glow": glow("#39ff14", 6, 95, 4),  # tight and strong
            "Stroke": dict(STYLES["Stroke"], size=3),
        }
        layer = Layer("Hero", character(), x=100, y=60, effects=effects, ordered=True)
        validate(layer)
        doc = Document((400, 320), [layer])
        out = np.asarray(doc.render()).astype(int)
        # Layer box corner (far from the disc) stays empty: no boxy glow.
        self.assertEqual(out[60 + 5, 100 + 5, 3], 0)
        # Just outside the disc edge (left side): stroke white.
        self.assertTrue((out[160, 100 + 48, :3] > 200).all())
        # Further out: tight green glow dominates near, wide purple further.
        near = out[160, 100 + 44]
        far = out[160, 100 + 22]
        self.assertGreater(near[1], near[0])
        self.assertGreater(far[2], far[1])
        self.assertGreater(near[3], far[3])
        # Inside the disc the face is unchanged.
        self.assertEqual(tuple(out[160, 200, :3]), (220, 180, 140))
        # Both glows contribute: removing the wide one changes far pixels.
        single = Document((400, 320), [Layer(
            "Hero", character(), x=100, y=60, ordered=True,
            effects={k: v for k, v in effects.items() if k != "Outer Glow #2"})])
        self.assertLess(np.asarray(single.render())[160, 100 + 22, 3], far[3])
        # PNG keeps alpha; the project keeps instances and order.
        png = self.root / "hero.png"
        doc.export(png)
        saved = np.asarray(Image.open(png))
        self.assertEqual(saved.shape[2], 4)
        self.assertTrue(np.array_equal(saved, out.astype(np.uint8)))
        project = self.root / "hero.pattimage"
        doc.save(project)
        reopened = Document.load(project)
        self.assertEqual(list(reopened.layers[0].effects), list(effects))
        self.assertTrue(reopened.layers[0].ordered)
        self.assertTrue(np.array_equal(np.asarray(reopened.render()), out))

    def test_order_and_switch(self):
        effects = {
            "Stroke": dict(STYLES["Stroke"]),
            "Drop Shadow": dict(STYLES["Drop Shadow"]),
            "Outer Glow": dict(STYLES["Outer Glow"], on=False),
        }
        # Older documents keep the fixed order of kinds.
        self.assertEqual(
            effect_order(effects, False), ["Drop Shadow", "Outer Glow", "Stroke"]
        )
        self.assertEqual(effect_order(effects, True), list(effects))
        a = Layer("A", character(), effects=effects)
        b = Layer("A", character(), effects={
            k: v for k, v in effects.items() if k != "Outer Glow"})
        self.assertTrue(np.array_equal(
            np.asarray(Document((260, 260), [a]).render()),
            np.asarray(Document((260, 260), [b]).render()),
        ))
        for bad in ({"Glow": {}}, {"Outer Glow #1": dict(STYLES["Outer Glow"])},
                    {"Outer Glow": dict(STYLES["Outer Glow"], on=1)}):
            with self.assertRaises(ValueError):
                validate(Layer("x", character(), effects=bad))

    def test_glow_strength_and_two_colors(self):
        legacy = dict(STYLES["Outer Glow"], color="#c400ff", size=20)
        filled = complete_effect("Outer Glow", legacy)
        self.assertEqual((filled["intensity"], filled["softness"]), (100, 100))
        validate(Layer("x", character(), effects={"Outer Glow": filled}))

        def render(fx):
            doc = Document((300, 300), [Layer("h", character(), x=50, y=50,
                                              effects={"Outer Glow": fx})])
            return np.asarray(doc.render()).astype(int)

        old = render(legacy)
        # An old effect draws exactly as before, also once the dialog filled
        # in the new settings with their legacy values.
        self.assertTrue(np.array_equal(old, render(filled)))
        # More intensity: a brighter glow just outside the edge.
        strong = render(dict(filled, intensity=250))
        self.assertGreater(strong[150, 50 + 44, 3], old[150, 50 + 44, 3])
        # Two colors: near the edge the first color, far out the second.
        two = render(dict(filled, color="#ff1838", end="#ffe600", intensity=200))
        near, far = two[150, 50 + 47], two[150, 50 + 30]
        self.assertGreater(near[0] - near[1], far[0] - far[1])
        with self.assertRaises(ValueError):
            validate(Layer("x", character(),
                           effects={"Outer Glow": dict(filled, intensity=999)}))

    def test_light_and_lens_effects(self):
        base = Document((300, 300), [Layer("h", character(), x=50, y=50)])
        plain = np.asarray(base.render()).astype(int)
        inside = plain[..., 3] > 0
        for kind in ("Bloom", "Light Sweep", "Rim Light", "Vignette",
                     "Directional Blur", "Bevel & Emboss", "Radial Blur",
                     "Chromatic Aberration"):
            fx = dict(STYLES[kind])
            layer = Layer("h", character(), x=50, y=50, effects={kind: fx})
            validate(layer)
            out = np.asarray(Document((300, 300), [layer]).render()).astype(int)
            self.assertFalse(np.array_equal(out, plain), kind)
            if kind in ("Light Sweep", "Rim Light", "Vignette", "Bevel & Emboss"):
                # Drawn only on the layer's own pixels.
                self.assertTrue((out[~inside] == plain[~inside]).all(), kind)
                self.assertTrue((out[..., 3] == plain[..., 3]).all(), kind)
            off = dict(fx, on=False)
            same = Document((300, 300), [Layer("h", character(), x=50, y=50,
                                               effects={kind: off})]).render()
            self.assertTrue(np.array_equal(np.asarray(same).astype(int), plain), kind)
        # Directional blur at 0 degrees smears sideways, not up and down.
        blur = Layer("h", character(), x=50, y=50,
                     effects={"Directional Blur": dict(STYLES["Directional Blur"])})
        out = np.asarray(Document((300, 300), [blur]).render())
        self.assertGreater(out[150, 95, 3], 0)  # 5 px left of the disc
        self.assertEqual(out[95, 150, 3], 0)  # 5 px above the disc

    def test_depth_and_lens_effects(self):
        def draw(kind, **changes):
            fx = dict(STYLES[kind], **changes)
            layer = Layer("h", character(), x=50, y=50, effects={kind: fx})
            validate(layer)
            return np.asarray(Document((300, 300), [layer]).render()).astype(int)

        plain = np.asarray(Document((300, 300), [
            Layer("h", character(), x=50, y=50)]).render()).astype(int)
        # Bevel lit from the upper left (120 degrees): that rim is brighter
        # than the plain face, the lower right rim darker.
        lit = draw("Bevel & Emboss", angle=135)
        self.assertGreater(lit[118, 118, :3].sum(), plain[118, 118, :3].sum())
        self.assertLess(lit[182, 182, :3].sum(), plain[182, 182, :3].sum())
        # Radial blur pushes the layer outward from its center.
        zoom = draw("Radial Blur", amount=40)
        self.assertGreater(zoom[150, 80, 3], 0)
        self.assertEqual(plain[150, 80, 3], 0)
        self.assertEqual(zoom[2, 2, 3], 0)
        # Chromatic aberration at 0 degrees: red fringe right, blue left.
        split = draw("Chromatic Aberration", distance=8)
        right, left = split[150, 244], split[150, 96]
        self.assertGreater(right[3], 0)
        self.assertGreater(right[0], right[2])
        self.assertGreater(left[2], left[0])

    def test_glow_presets_scale(self):
        self.assertEqual(glow_preset("Empatti Green")["size"], 22)
        self.assertEqual(glow_preset("Empatti Green", 1080)["size"], 33)
        self.assertEqual(glow_preset("Death Knight")["color"], "#c400ff")
        for name in GLOW_PRESETS:
            validate(Layer("g", character(), effects={"Outer Glow": glow_preset(name)}))



class ExportSizes(unittest.TestCase):
    def test_estimate_matches_the_real_file(self):
        import tempfile

        from pattimage.engine import Document, Layer, export_sizes

        rng = np.random.default_rng(1)
        noise = Image.fromarray(rng.integers(0, 255, (180, 320, 4), dtype=np.uint8))
        doc = Document((320, 180), (Layer("Noise", noise),))
        sizes = export_sizes(doc.render(), quality=80)
        with tempfile.TemporaryDirectory() as tmp:
            for kind, ext in (("PNG", ".png"), ("JPEG", ".jpg"), ("WEBP", ".webp")):
                path = Path(tmp) / ("x" + ext)
                doc.export(path, quality=80)
                self.assertEqual(path.stat().st_size, sizes[kind], kind)


if __name__ == "__main__":
    unittest.main(verbosity=2)
