"""Run python tests/ecosystem/test_editor.py from the repository root."""

import json
import os
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import numpy as np
import shared
from exchange import SharedImages, folder
from PattiHub import Hub
from Pattimage import Editor
from pattimage.dialogs import New, Styles, Text
from pattimage.engine import MODES, STYLES, Document, Layer, modify, wand
from PIL import Image, ImageDraw
from PySide6.QtCore import QPointF, Qt, QTimer
from PySide6.QtTest import QTest
from PySide6.QtWidgets import QApplication, QInputDialog, QSpinBox


class Thumbnail(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)
        shared.LOCAL = cls.root

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def window(self, kind=Editor):
        w = kind()
        w.setAttribute(Qt.WA_DontShowOnScreen)
        w.show()
        self.app.processEvents()
        self.addCleanup(w.deleteLater)
        return w

    def test_brush_alt_drag_and_text_glow(self):
        w = self.window()
        w.install_doc(Document((400, 300)))
        w.add(Layer("Base", Image.new("RGBA", (400, 300), "#ffffff")))
        w.tool("Brush")
        w.brush.setValue(30)
        w.soft.setValue(50)
        w.canvas.fit()
        self.app.processEvents()
        before = w.doc.render().tobytes()
        view = w.canvas.viewport()
        a = view.rect().center()
        b = a + QPointF(40, -30).toPoint()
        QTest.mousePress(view, Qt.RightButton, Qt.AltModifier, a)
        QTest.mouseMove(view, b)
        QTest.mouseRelease(view, Qt.RightButton, Qt.AltModifier, b)
        self.assertGreater(w.brush.value(), 30)
        self.assertEqual(w.soft.value(), 65)
        self.assertEqual(before, w.doc.render().tobytes())
        layer = Layer("Text", text="Title")
        dialog = Text(w, layer)
        for control, _ in dialog.glow_controls.values():
            control.setChecked(True)
        values = dialog.values()
        self.assertEqual(set(values["effects"]), {"Inner Glow", "Outer Glow"})
        self.assertTrue(values["enabled"])
        self.assertFalse(layer.effects)
        w.add(Layer(**values))
        self.assertIsNotNone(w.doc.render())
        edit = Text(w, w.doc.layer)
        self.assertTrue(all(c.isChecked() for c, _ in edit.glow_controls.values()))
        edit.glow_controls["Inner Glow"][0].setChecked(False)
        self.assertFalse(edit.values()["effects"]["Inner Glow"]["on"])
        self.assertTrue(w.doc.layer.effects["Inner Glow"].get("on", True))
        for glow in ("Inner Glow", "Outer Glow"):
            QTimer.singleShot(0, lambda: QApplication.activeModalWidget().accept())
            w.styles(glow=glow)
        self.assertEqual(len(w.doc.layer.effects), 2)

    def sprite(self):
        im = Image.new("RGBA", (128, 140))
        draw = ImageDraw.Draw(im)
        draw.ellipse((10, 5, 118, 110), fill="#66bfff")
        draw.rectangle((34, 73, 92, 131), fill="#1f6abe")
        draw.ellipse((49, 25, 69, 47), fill=(0, 0, 0, 0))
        im.putpixel((5, 5), (255, 0, 0, 97))
        return im

    def test_workflow(self):
        w = self.window()
        w.error = self.fail
        bg = self.root / "Arena.png"
        char = self.root / "Avatar.png"
        item = self.root / "Item.png"
        Image.new("RGBA", (1280, 720), "#171f38").save(bg)
        self.sprite().save(char)
        Image.new("RGBA", (64, 64), "#eeba55").save(item)
        original = char.read_bytes()
        w.import_images([bg, char, item])
        w.reorder(-1)
        self.assertEqual([l.name for l in w.doc.layers], ["Arena", "Item", "Avatar"])
        w.list.setCurrentRow(0)
        w.fields["width"].setValue(256)
        w.change(pixel=True, x=800, y=165)
        w.duplicate()
        self.app.processEvents()
        point = w.list.visualItemRect(w.list.item(0)).center()
        QTest.mouseClick(w.list.viewport(), Qt.LeftButton, Qt.ControlModifier, point)
        d = w.doc
        self.assertEqual(d.selection.getpixel((810, 175)), 97)
        self.assertEqual(d.selection.getpixel((920, 230)), 0)
        with patch.object(QInputDialog, "getInt", return_value=(5, True)):
            w.modify("Contract")
        w.delete()
        self.assertEqual(d.layer.image.getpixel((75, 60))[3], 0)
        self.assertEqual(d.layer.image.getpixel((10, 57))[3], 255)
        w.history()
        self.assertEqual(d.layer.image.getpixel((75, 60))[3], 255)
        w.history(True)
        self.assertEqual(d.layer.image.getpixel((75, 60))[3], 0)
        w.select(None)
        w.change(
            effects={
                k: STYLES[k]
                for k in ("Inner Glow", "Outer Glow", "Drop Shadow", "Color Overlay")
            }
        )
        w.add(
            Layer(
                "Title",
                text="First title",
                x=95,
                y=260,
                size=76,
                effects={k: STYLES[k] for k in ("Stroke", "Drop Shadow", "Outer Glow")},
            )
        )
        w.change(text="Arena Finals")
        w.list.setCurrentRow(w.list.count() - 1)
        w.change(brightness=70, blur=2)
        path = self.root / "Final.pattimage"
        d.save(path)
        preview = d.render().tobytes()
        self.assertTrue(w.close())
        w = self.window()
        w.open(path)
        loaded = w.doc
        self.assertEqual(len(loaded.layers), 5)
        self.assertEqual(loaded.layer.text, "Arena Finals")
        self.assertEqual(loaded.render().tobytes(), preview)
        for ext in ("png", "jpg", "webp"):
            out = path.with_suffix("." + ext)
            loaded.export(out)
            with Image.open(out) as image:
                self.assertEqual(image.size, (1280, 720))
                if ext == "png":
                    self.assertEqual(image.convert("RGBA").tobytes(), preview)
                else:
                    self.assertGreater(
                        image.convert("RGB").getpixel((640, 360))[0], 100
                    )
        w.change(text="Still editable")
        self.assertNotEqual(loaded.render().tobytes(), preview)
        self.assertEqual(original, char.read_bytes())

    def test_alpha(self):
        layer = Layer(
            "Sprite", self.sprite(), angle=30, width=155, height=163, x=-22, y=3
        )
        doc = Document((200, 205), [layer])
        mask = layer.on_canvas(doc.size).getchannel("A")
        self.assertEqual(mask.getbbox()[0], 0)
        self.assertGreater(
            sum(modify(mask, "Expand", 4).get_flattened_data()),
            sum(mask.get_flattened_data()),
        )
        doc.select(modify(mask, "Feather", 6))
        doc.delete_pixels()
        self.assertTrue(
            any(
                0 < a < 255
                for a in doc.layer.image.getchannel("A").get_flattened_data()
            )
        )
        self.assertEqual(wand(layer.image, (0, 0), 0).getpixel((57, 34)), 0)
        self.assertEqual(wand(layer.image, (0, 0), 0, False).getpixel((57, 34)), 255)
        doc.select(mask)
        doc.select(mask, "Subtract")
        self.assertIsNone(doc.selection.getbbox())
        doc.update(fill=0, effects={"Stroke": STYLES["Stroke"]})
        self.assertTrue(doc.render().getbbox())
        doc.update(enabled=False)
        self.assertFalse(doc.render().getbbox())

    def test_canvas_and_recovery(self):
        w = self.window()
        w.error = self.fail
        w.add(Layer("Avatar", self.sprite(), x=230, y=125))
        view = w.canvas
        view.fit()
        for tool in ("Rectangle", "Ellipse", "Lasso"):
            w.tools[tool].click()
            start = view.mapFromScene(QPointF(200, 100))
            mid = view.mapFromScene(QPointF(370, 110))
            end = view.mapFromScene(QPointF(380, 270))
            QTest.mousePress(view.viewport(), Qt.LeftButton, Qt.NoModifier, start)
            QTest.mouseMove(view.viewport(), mid)
            QTest.mouseRelease(view.viewport(), Qt.LeftButton, Qt.NoModifier, end)
            self.assertTrue(w.doc.selection.getbbox(), tool)
        w.mask()
        self.assertIsNotNone(w.doc.layer.mask)
        w.invert_mask()
        w.change(angle=20, effects=STYLES)
        w.recovery = self.root / "recovery.pattimage"
        w.autosave()
        self.assertTrue(w.dirty())
        restored = self.window()
        restored.open(w.recovery, True)
        self.assertIsNone(restored.path)
        self.assertTrue(restored.dirty())
        self.assertEqual(restored.doc.render().tobytes(), w.doc.render().tobytes())
        self.assertEqual(restored.doc.layer.effects, STYLES)

    def test_launch_failure(self):
        with (
            patch.object(
                shared, "program", return_value=(self.root / "missing.exe", [])
            ),
            patch.object(shared.QMessageBox, "warning") as warning,
        ):
            self.assertFalse(shared.launch(None, "studio"))
            warning.assert_called_once()

    def test_workspace(self):
        w = self.window()
        w.add(Layer("Avatar", self.sprite(), x=220, y=125))
        self.assertFalse(w.windowIcon().isNull())
        self.assertTrue(w.brand.isVisible())
        self.assertTrue(all(not b.icon().isNull() for b in w.tools.values()))
        w.canvas.fit()
        w.resize(1100, 700)
        # Resize is followed by a queued fit after splitter geometry settles.
        QTest.qWait(50)
        self.assertLessEqual(
            w.doc.size[0] * w.canvas.transform().m11(), w.canvas.viewport().width()
        )
        pixels = w.doc.render().tobytes()
        w.canvas.toggle_grid()
        w.canvas.zoom(1.2)
        self.assertEqual(w.doc.render().tobytes(), pixels)
        w.opacity_slider.setSliderDown(True)
        w.opacity_slider.setValue(47)
        self.assertEqual(w.doc.layer.opacity, 100)
        w.opacity_slider.setSliderDown(False)
        self.assertEqual(w.doc.layer.opacity, 47)
        w.history()
        self.assertEqual(w.doc.layer.opacity, 100)
        before = w.ink.text()
        QTest.mouseClick(
            w.spectrum, Qt.LeftButton, Qt.NoModifier, w.spectrum.rect().center()
        )
        self.assertNotEqual(w.ink.text(), before)

    def test_history_and_healing(self):
        """Owner request 2026-12-17: History panel, Spot Healing brush and
        Content-Aware Fill, as in Photoshop."""
        w = self.window()
        w.error = self.fail
        w.install_doc(Document((120, 80)))
        w.add(Layer("Base", Image.new("RGBA", (120, 80), "#3070c0")))
        w.change(opacity=50)
        w.canvas_turn(180)
        labels, current = w.doc.steps()
        self.assertEqual(labels, ["Open", "Add Layer", "Opacity", "Rotate Canvas"])
        self.assertEqual(current, 3)
        self.assertEqual(w.history_list.count(), 4)
        self.assertEqual(w.history_list.currentRow(), 3)
        # Clicking an older step goes back to it; the later ones stay greyed
        # until the next edit throws them away.
        w.history_jump(1)
        self.assertEqual(w.doc.layer.opacity, 100)
        self.assertEqual(w.doc.steps(), (labels, 1))
        w.history_jump(3)
        self.assertEqual(w.doc.layer.opacity, 50)
        w.history_jump(1)
        w.change(name="Sky")
        self.assertEqual(w.doc.steps(), (["Open", "Add Layer", "Rename Layer"], 2))

        # A bright scratch healed from the blue around it.
        base = Image.new("RGBA", (120, 80), "#3070c0")
        ImageDraw.Draw(base).rectangle((50, 30, 60, 40), fill="#ffffff")
        w.install_doc(Document((120, 80)))
        w.add(Layer("Photo", base))
        spot = Image.new("L", (120, 80))
        ImageDraw.Draw(spot).ellipse((46, 26, 64, 44), fill=255)
        w.paint(spot, "Healing", ready=True)
        r, g, b, _ = w.doc.render().getpixel((55, 35))
        self.assertLess(abs(r - 0x30) + abs(g - 0x70) + abs(b - 0xC0), 30)
        self.assertEqual(w.doc.steps()[0][-1], "Spot Healing")

        # Content-Aware Fill removes the selected logo.
        base = Image.new("RGBA", (120, 80), "#20a040")
        ImageDraw.Draw(base).rectangle((10, 10, 30, 20), fill="#ff0000")
        w.install_doc(Document((120, 80)))
        w.add(Layer("Photo", base))
        sel = Image.new("L", (120, 80))
        ImageDraw.Draw(sel).rectangle((8, 8, 32, 22), fill=255)
        w.select(sel)
        w.content_aware_fill()
        r, g, b, _ = w.doc.render().getpixel((20, 15))
        self.assertLess(abs(r - 0x20) + abs(g - 0xA0) + abs(b - 0x40), 30)
        self.assertEqual(w.doc.render().getpixel((100, 60))[:3], (0x20, 0xA0, 0x40))

    def test_curves_and_more_adjustments(self):
        """Owner request 2026-12-17: Curves, Shadows/Highlights, Channel
        Mixer, Gradient Map, Auto Tone/Color and Select > Subject."""
        from pattimage import adjust

        table = adjust.curve_table((0, 64, 128, 191, 255))
        self.assertLess(abs(table[128] * 255 - 128), 1.5)
        s_curve = adjust.curve_table((0, 40, 128, 215, 255))
        self.assertLess(s_curve[64], table[64])
        self.assertGreater(s_curve[191], table[191])
        self.assertTrue((np.diff(s_curve) >= -1e-6).all())  # never folds back

        ramp = Image.fromarray(np.tile(np.linspace(0, 255, 64).astype("uint8"), (16, 1)))
        ramp = ramp.convert("RGBA")
        dark = adjust.apply(ramp, "Shadows/Highlights", (80, 0, 30))
        self.assertGreater(dark.getpixel((8, 8))[0], ramp.getpixel((8, 8))[0])
        self.assertLessEqual(abs(dark.getpixel((63, 8))[0] - 255), 2)
        mono = adjust.apply(Image.new("RGBA", (4, 4), (200, 40, 40, 255)), "Channel Mixer",
                            (100, 100, 100, 1))
        r, g, b, _ = mono.getpixel((0, 0))
        self.assertEqual(r, g)
        self.assertEqual(g, b)
        mapped = adjust.apply(ramp, "Gradient Map", (240, 40, 80, 100))
        lo, hi = mapped.getpixel((4, 8)), mapped.getpixel((58, 8))
        self.assertGreater(lo[2], lo[0])  # blue shadows
        self.assertGreater(hi[0], hi[2])  # warm highlights
        dull = Image.new("RGBA", (10, 10), (90, 100, 110, 255))
        ImageDraw.Draw(dull).rectangle((0, 0, 4, 9), fill=(60, 70, 80, 255))
        toned = adjust.apply(dull, "Auto Tone")
        self.assertEqual(toned.getpixel((0, 0))[:3], (0, 0, 0))
        self.assertEqual(toned.getpixel((9, 9))[:3], (255, 255, 255))
        cast = Image.new("RGBA", (10, 10), (150, 120, 100, 255))
        ImageDraw.Draw(cast).rectangle((0, 0, 4, 9), fill=(110, 90, 70, 255))
        fixed = adjust.apply(cast, "Auto Color").getpixel((7, 7))
        self.assertLess(max(fixed[:3]) - min(fixed[:3]), 30)  # was 50 apart

        w = self.window()
        w.error = self.fail
        w.install_doc(Document((120, 80)))
        photo = Image.new("RGBA", (120, 80), "#2a6fd6")
        ImageDraw.Draw(photo).ellipse((40, 15, 80, 65), fill="#f0c020")
        w.add(Layer("Photo", photo))
        hint = Image.new("L", (120, 80))
        ImageDraw.Draw(hint).rectangle((30, 8, 90, 72), fill=255)
        w.select(hint)
        w.select_subject()
        sel = w.doc.selection
        self.assertGreater(sel.getpixel((60, 40)), 200)
        self.assertLess(sel.getpixel((5, 5)), 50)
        self.assertLess(sel.getpixel((33, 10)), 128)

    def test_more_filters(self):
        """Owner request 2026-12-17: more of Photoshop's Filter menu."""
        from pattimage import filters

        base = Image.new("RGBA", (64, 48), (60, 90, 140, 255))
        ImageDraw.Draw(base).rectangle((24, 16, 40, 32), fill=(250, 250, 240, 255))
        base.putpixel((5, 5), (255, 0, 0, 255))
        for kind, setting in filters.FILTERS.items():
            out = filters.apply(base, kind, setting[4])
            self.assertEqual((out.size, out.mode), (base.size, "RGBA"), kind)
        speck = filters.apply(base, "Dust & Scratches", 2).getpixel((5, 5))
        self.assertLess(abs(speck[0] - 60), 10)  # the red dot is gone
        flat = filters.apply(base, "High Pass", 5).getpixel((60, 44))
        self.assertTrue(all(abs(c - 128) <= 2 for c in flat[:3]))
        edge = filters.apply(base, "Find Edges", 100)
        self.assertLess(edge.getpixel((24, 24))[0], edge.getpixel((60, 44))[0])
        dark = filters.apply(base, "Vignette", 80)
        self.assertLess(dark.getpixel((0, 0))[2], dark.getpixel((32, 4))[2])
        bloom = filters.apply(base, "Bloom", 150)
        self.assertGreater(bloom.getpixel((42, 24))[0], base.getpixel((42, 24))[0])
        zoom = filters.apply(base, "Radial Blur", 40)
        self.assertGreater(zoom.getpixel((44, 24))[0], base.getpixel((44, 24))[0])

    def test_photoshop_more(self):
        """Owner request 2026-12-17: more of Photoshop: gradient, paint bucket,
        retouch brushes, adjustments, image/canvas size, rotate, merge."""
        from pattimage import adjust

        w = self.window()
        w.error = self.fail
        w.install_doc(Document((200, 100)))
        w.add(Layer("Base", Image.new("RGBA", (200, 100), "#808080")))
        w.set_color("#0000ff")
        w.strength.setValue(100)
        # Gradient: full colour at the start, nothing at the end.
        w.gradient_kind.setCurrentText("Linear")
        w.fill_gradient((0, 50), (199, 50))
        out = w.doc.render()
        self.assertEqual(out.getpixel((0, 50))[:3], (0, 0, 255))
        self.assertEqual(out.getpixel((199, 50))[:3], (128, 128, 128))
        r, _g, b, _ = out.getpixel((100, 50))
        self.assertTrue(50 < b - r < 200, out.getpixel((100, 50)))
        # Paint bucket fills only the similar, connected area.
        w.install_doc(Document((200, 100)))
        base = Image.new("RGBA", (200, 100), "#ffffff")
        ImageDraw.Draw(base).rectangle((100, 0, 199, 99), fill="#000000")
        w.add(Layer("Base", base))
        w.set_color("#ff0000")
        w.tolerance.setValue(10)
        w.contiguous.setChecked(True)
        w.bucket((20, 20))
        out = w.doc.render()
        self.assertEqual(out.getpixel((20, 20))[:3], (255, 0, 0))
        self.assertEqual(out.getpixel((150, 20))[:3], (0, 0, 0))
        # Retouch: Dodge lightens where painted only.
        w.retouch_mode.setCurrentText("Dodge")
        mask = Image.new("L", (200, 100))
        ImageDraw.Draw(mask).rectangle((100, 0, 149, 99), fill=255)
        w.paint(mask, "Retouch", ready=True)
        out = w.doc.render()
        self.assertGreater(out.getpixel((120, 50))[0], 0)
        self.assertEqual(out.getpixel((180, 50))[:3], (0, 0, 0))
        # Adjustments keep transparency and greys stay grey under Hue/Sat.
        grey = Image.new("RGBA", (4, 4), (100, 100, 100, 77))
        for kind in adjust.ADJUSTMENTS:
            self.assertEqual(adjust.apply(grey, kind).getchannel("A").getextrema(), (77, 77), kind)
        sat = adjust.apply(grey, "Hue/Saturation", [90, 80, 0]).getpixel((0, 0))
        self.assertEqual(sat[0], sat[1])
        self.assertEqual(adjust.apply(grey, "Levels", [0, 100, 200]).getpixel((0, 0))[0], 128)
        for mode in adjust.RETOUCH:
            self.assertEqual(adjust.retouch(grey, mode).size, (4, 4))
        w.adjustment("Invert Colors", ())
        self.assertEqual(w.doc.render().getpixel((180, 50))[:3], (255, 255, 255))
        # Image Size scales the layers, Canvas Size keeps them and anchors.
        w.image_size((100, 50))
        self.assertEqual(w.doc.size, (100, 50))
        self.assertEqual(w.doc.render().getpixel((90, 25))[:3], (255, 255, 255))
        w.canvas_size((140, 50), "Left")
        self.assertEqual(w.doc.size, (140, 50))
        self.assertEqual(w.doc.render().getpixel((90, 25))[:3], (255, 255, 255))
        self.assertEqual(w.doc.render().getpixel((130, 25))[3], 0)
        # Rotate the canvas: the right half (white) goes to the bottom.
        w.install_doc(Document((200, 100)))
        w.add(Layer("Base", base))
        w.canvas_turn(90)
        self.assertEqual(w.doc.size, (100, 200))
        out = w.doc.render()
        self.assertEqual(out.getpixel((50, 180))[:3], (0, 0, 0))
        self.assertEqual(out.getpixel((50, 20))[:3], (255, 255, 255))
        w.canvas_turn(270)
        self.assertEqual(w.doc.render().getpixel((150, 50))[:3], (0, 0, 0))
        w.run(lambda: w.doc.flip(True))
        self.assertEqual(w.doc.render().getpixel((50, 50))[:3], (0, 0, 0))
        # Merge down: one layer showing both.
        dot = Image.new("RGBA", (10, 10), "#00ff00")
        w.add(Layer("Dot", dot, x=5, y=5, opacity=50))
        before = w.doc.render()
        w.merge_down()
        self.assertEqual(len(w.doc.layers), 1)
        after = w.doc.render()
        self.assertEqual(after.getpixel((8, 8)), before.getpixel((8, 8)))
        w.add(Layer("Dot", dot, x=150, y=50))
        w.add(Layer("Hidden", dot, visible=False))
        w.merge_visible()
        self.assertEqual([l.name for l in w.doc.layers], ["Hidden", "Merged"])
        self.assertEqual(w.doc.render().getpixel((155, 55))[:3], (0, 255, 0))
        w.history()
        self.assertEqual(len(w.doc.layers), 3)
        # Clone Stamp: Alt-click a source, paint elsewhere, the source shows.
        w.install_doc(Document((200, 100)))
        art = Image.new("RGBA", (200, 100), "#ffffff")
        ImageDraw.Draw(art).rectangle((10, 10, 40, 40), fill="#00ff00")
        w.add(Layer("Art", art))
        w.set_clone_source((25, 25))
        w.start_clone((125, 25))
        spot = Image.new("L", (200, 100))
        ImageDraw.Draw(spot).ellipse((115, 15, 135, 35), fill=255)
        w.paint(spot, "Clone", ready=True)
        self.assertEqual(w.doc.render().getpixel((125, 25))[:3], (0, 255, 0))
        self.assertEqual(w.doc.render().getpixel((160, 25))[:3], (255, 255, 255))
        # Edit > Stroke round the selection; Select > Color Range.
        box = Image.new("L", (200, 100))
        ImageDraw.Draw(box).rectangle((60, 30, 139, 69), fill=255)
        w.select(box)
        w.set_color("#ff0000")
        w.stroke_selection(6, "Outside")
        out = w.doc.render()
        self.assertEqual(out.getpixel((57, 50))[:3], (255, 0, 0))
        self.assertEqual(out.getpixel((100, 50))[:3], (255, 255, 255))
        w.set_color("#00ff00")
        w.color_range(20)
        self.assertEqual(w.doc.selection.getpixel((25, 25)), 255)
        self.assertEqual(w.doc.selection.getpixel((100, 50)), 0)
        w.turn_layer(90)
        self.assertEqual(w.doc.layer.angle, 90)

    def test_photoshop_tools(self):
        """Owner request 2026-12-16: Photoshop-like brush, filters with an
        amount (Gaussian Blur), zoom at the mouse, Cut keeps the selection."""
        from pattimage import filters
        from pattimage.brush import Stroke, dab

        # Hardness: a hard dab is solid to its rim, a soft one fades.
        hard, soft = dab(41, 100), dab(41, 0)
        self.assertGreater(hard[20, 4], 0.99)
        self.assertLess(soft[20, 4], 0.2)
        self.assertGreater(soft[20, 20], 0.99)
        # A stroke is even (dabs every 10 %), and opacity does not build up.
        stroke = Stroke((300, 100), 20, 100, 50)
        stroke.to(20, 50)
        stroke.to(280, 50)
        line = np.asarray(stroke.image())[50, 20:281]
        self.assertTrue((line == 128).all(), line)

        w = self.window()
        w.error = self.fail
        w.install_doc(Document((400, 300)))
        w.add(Layer("Base", Image.new("RGBA", (400, 300), "#ffffff")))
        w.set_color("#ff0000")
        w.tool("Brush")
        w.brush.setValue(30)
        w.soft.setValue(100)
        w.strength.setValue(100)
        w.canvas.fit()
        self.app.processEvents()
        view = w.canvas
        a = view.mapFromScene(QPointF(50, 150))
        b = view.mapFromScene(QPointF(350, 150))
        QTest.mousePress(view.viewport(), Qt.LeftButton, Qt.NoModifier, a)
        for i in range(1, 11):
            QTest.mouseMove(view.viewport(), a + (b - a) * i / 10)
        self.app.processEvents()
        self.assertIsNotNone(view.stroke_item)  # shown while painting
        QTest.mouseRelease(view.viewport(), Qt.LeftButton, Qt.NoModifier, b)
        out = w.doc.render()
        self.assertEqual(out.getpixel((200, 150))[:3], (255, 0, 0))
        self.assertEqual(out.getpixel((200, 100))[:3], (255, 255, 255))
        self.assertIsNone(view.stroke_item)
        # [ and ] change the brush size.
        QTest.keyClick(view, Qt.Key_BracketRight)
        self.assertEqual(w.brush.value(), 35)

        # Zoom keeps the point under the mouse in place.
        at = view.mapFromScene(QPointF(300, 80))
        view.zoom(2, at)
        here = view.mapToScene(at)
        self.assertAlmostEqual(here.x(), 300, delta=2)
        self.assertAlmostEqual(here.y(), 80, delta=2)

        # Filters: Gaussian Blur with an amount, only inside the selection.
        self.assertIn("Gaussian Blur", filters.FILTERS)
        mask = Image.new("L", (400, 300))
        ImageDraw.Draw(mask).rectangle((0, 0, 199, 299), fill=255)
        w.select(mask)
        w.filter("Gaussian Blur", 20)
        out = w.doc.render()
        self.assertNotEqual(out.getpixel((150, 140))[:3], (255, 0, 0))  # blurred edge
        self.assertEqual(out.getpixel((300, 150))[:3], (255, 0, 0))  # outside: sharp
        w.history()

        # Cut keeps the selected area; outside it the layer becomes clear.
        box = Image.new("L", (400, 300))
        ImageDraw.Draw(box).rectangle((100, 100, 199, 199), fill=255)
        w.select(box)
        w.copy(True)
        layer = w.doc.layer.on_canvas(w.doc.size)
        self.assertEqual(layer.getpixel((150, 150))[3], 255)
        self.assertEqual(layer.getpixel((20, 20))[3], 0)

    def test_shared_images(self):
        editor = self.window()
        editor.error = self.fail
        folder().mkdir(parents=True, exist_ok=True)
        frame = folder() / "Frame-çizim.png"
        Image.new("RGBA", (1920, 1080), (18, 48, 211, 165)).save(frame)
        source = frame.read_bytes()
        editor.open(frame)
        self.assertEqual(editor.doc.size, (1920, 1080))
        self.assertEqual(editor.suggested.parent, Path.home() / "Pictures")
        original = editor.doc.state()
        artwork = editor.share_artwork()
        second = editor.share_artwork()
        self.assertNotEqual(artwork, second)
        self.assertEqual(artwork.parent, folder(True))
        self.assertEqual(editor.doc.state(), original)
        with Image.open(artwork) as out:
            self.assertEqual(out.size, (1920, 1080))
            self.assertEqual(out.tobytes(), editor.doc.render().tobytes())
        gallery = SharedImages(editor, importing=True)
        gallery.kind.setCurrentIndex(1)
        gallery.search.setText(artwork.name)
        gallery.load_one()
        self.assertEqual(gallery.path(), artwork)
        self.assertTrue(gallery.open_button.isEnabled())
        gallery.reject()
        target = self.window()
        target.error = self.fail
        target.import_images([frame], fit=True)
        self.assertEqual(target.doc.layer.image.size, (1920, 1080))
        self.assertEqual((target.doc.layer.width, target.doc.layer.height), (1280, 720))
        target.history()
        self.assertFalse(target.doc.layers)
        self.assertEqual(frame.read_bytes(), source)

    def test_shared_thumbnail(self):
        folder().mkdir(parents=True, exist_ok=True)
        source = folder() / "Frame-portrait.png"
        Image.new("RGB", (720, 1280), "orange").save(source)
        hub = self.window(Hub)

        def choose():
            dialog = hub.findChild(SharedImages)
            dialog.search.setText("portrait")
            dialog.load_one()
            dialog.thumbnail.setChecked(True)
            dialog.open_button.click()

        with patch("PattiHub.launch", return_value=True) as start:
            QTimer.singleShot(0, choose)
            hub.shared_images()
            start.assert_called_once_with(hub, "Pattimage", "--thumbnail-from", str(source))
        editor = self.window()
        editor.error = self.fail
        editor.thumbnail_from(source)
        self.assertEqual(editor.doc.size, (1280, 720))
        self.assertEqual(editor.doc.layer.image.size, (720, 1280))
        self.assertLess(editor.doc.layer.y, 0)
        self.assertEqual(editor.doc.render().getbbox(), (0, 0, 1280, 720))
        saved = self.root / "Frame-thumb.pattimage"
        editor.doc.save(saved)
        self.assertEqual(Document.load(saved).layer.image.size, (720, 1280))

    def test_unavailable_shared_image(self):
        window = self.window()
        folder().mkdir(parents=True, exist_ok=True)
        damaged = folder() / "bad-frame.png"
        damaged.write_bytes(b"not a png")
        gallery = SharedImages(window)
        gallery.search.setText("bad-frame")
        gallery.load_one()
        self.assertFalse(gallery.open_button.isEnabled())
        self.assertIsNone(gallery.path())
        gallery.search.setText("nothing-matches")
        self.assertEqual(gallery.grid.count(), 0)
        gallery.reject()

    def test_recovery_reuse_and_failure(self):
        w = self.window()
        w.recovery = self.root / "saved-once.pattimage"
        w.add(Layer("A", self.sprite()))
        with patch.object(w.doc, "save", wraps=w.doc.save) as save:
            w.autosave()
            w.autosave()
            w.alpha(0)
            w.autosave()
            self.assertEqual(save.call_count, 1)
            w.change(x=8)
            w.autosave()
            self.assertEqual(save.call_count, 2)
            w.recovery.unlink()
            w.autosave()
            self.assertEqual(save.call_count, 3)
        previous = w.recovery.read_bytes()
        w.change(x=10)
        with patch.object(Document, "save", side_effect=OSError("disk full")):
            w.autosave()
        self.assertEqual(previous, w.recovery.read_bytes())
        w.autosave()
        self.assertEqual(Document.load(w.recovery).layer.x, 10)
        w.remove()
        w.autosave()
        self.assertFalse(w.dirty())
        self.assertFalse(w.recovery.exists())
        w.history()
        w.doc.save(self.root / "nonempty.pattimage")
        w.remove()
        w.autosave()
        self.assertTrue(w.dirty())
        self.assertFalse(Document.load(w.recovery).layers)

    def test_recover_current_copy(self):
        w = self.window()
        w.recovery = self.root / "active-session.pattimage"
        w.add(Layer("A", self.sprite()))
        w.autosave()
        source = w.recovery
        with patch.object(w, "confirm", return_value=True):
            w.open(source, True)
        self.assertIsNone(w.path)
        self.assertTrue(w.dirty())
        self.assertNotEqual(w.recovery, source)
        self.assertTrue(source.is_file())
        self.assertIn("recovered", w.suggested.name)

    def test_recovery_after_abrupt_exit(self):
        # Fresh app data and real independent interpreters, including the normal
        # Open path a user takes when dragging an autosave from Explorer.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            env = dict(os.environ, LOCALAPPDATA=tmp, APPDATA=tmp, QT_QPA_PLATFORM="offscreen")

            def session(body):
                script = """
import os
from pathlib import Path
from unittest.mock import patch
from PIL import Image
from PySide6.QtWidgets import QApplication
from Pattimage import Editor, Layer
app = QApplication([])
w = Editor()
def fail(exc):
    raise AssertionError(str(exc))
w.error = fail
""" + body
                subprocess.run(
                    [sys.executable, "-c", script],
                    cwd=Path(__file__).resolve().parents[2] / "apps",
                    env=env, check=True, timeout=30,
                )

            session("""
w.add(Layer("Avatar", Image.new("RGBA", (16, 16), (20, 30, 40, 127)), x=10))
w.add(Layer("Title", text="Arena"))
w.autosave()
assert w.recovery.is_file()
os._exit(0)
""")
            snapshots = root / "PattiCreative" / "Recovery"
            source, = snapshots.glob("*.pattimage")
            before = source.read_bytes()
            session("""
source, = w.recovery_dir.glob("*.pattimage")
w.open(source)
assert w.path is None and w.dirty()
assert w.recovery != source
assert w.doc.layers[0].image.getpixel((0, 0)) == (20, 30, 40, 127)
assert w.doc.layer.text == "Arena"
w.change(text="Edited")
w.autosave()
assert w.recovery.is_file()
target = Path(os.environ["LOCALAPPDATA"]) / "recovered.pattimage"
with patch("Pattimage.QFileDialog.getSaveFileName", return_value=(str(target), "")):
    assert w.save()
assert w.close()
""")
            self.assertEqual(source.read_bytes(), before)
            self.assertEqual(list(snapshots.glob("*.pattimage")), [source])
            self.assertEqual(Document.load(root / "recovered.pattimage").layer.text, "Edited")
            self.assertEqual(Document.load(source).layer.text, "Arena")

    def test_recovery_confirmation_preserves_snapshot(self):
        w = self.window()
        w.add(Layer("Before", self.sprite()))
        w.autosave()
        source = w.recovery
        original = source.read_bytes()
        w.change(name="After")
        with patch.object(w, "confirm", return_value=False):
            w.open(source)
        self.assertEqual(w.recovery, source)
        self.assertEqual(w.doc.layer.name, "After")
        target = self.root / "before-recovery.pattimage"
        with (
            patch.object(w, "confirm", side_effect=w.save),
            patch("Pattimage.QFileDialog.getSaveFileName", return_value=(str(target), "")),
        ):
            w.open(source)
        self.assertEqual(source.read_bytes(), original)
        self.assertEqual(Document.load(target).layer.name, "After")
        self.assertEqual(w.doc.layer.name, "Before")
        self.assertNotEqual(source, w.recovery)

    def test_save_as_cannot_replace_snapshot(self):
        w = self.window()
        w.add(Layer("Avatar", self.sprite()))
        w.autosave()
        before = w.recovery.read_bytes()
        w.change(x=42)
        with (
            patch("Pattimage.QFileDialog.getSaveFileName", return_value=(str(w.recovery), "")),
            patch.object(w, "error") as error,
        ):
            self.assertFalse(w.save(True))
            self.assertIn("outside the recovery folder", str(error.call_args.args[0]))
        self.assertEqual(w.recovery.read_bytes(), before)
        self.assertTrue(w.dirty())

    def test_project_manifest_validation(self):
        hub = self.window(Hub)
        editor = self.window()
        editor.add(Layer("Unsaved", self.sprite()))
        original = editor.doc
        path = self.root / "empty-canvas.pattimage"
        Document((32, 32)).save(path)
        self.assertEqual(Document.load(path).layers, ())
        self.assertIn("0 layers", hub.project_preview(path, path.stat())[0])
        with zipfile.ZipFile(path) as archive:
            preview = archive.read("preview.png")
        for index, invalid in enumerate([
            {"layers": {}}, {"layers": ""}, {"layers": None}, {"layers": [None]},
            {"layers": [{}]}, {"version": True}, {"size": [8000, 4001]},
        ]):
            with self.subTest(invalid=invalid):
                path = self.root / f"invalid-{index}.pattimage"
                data = {"version": 1, "size": [32, 32], "layers": [], **invalid}
                with zipfile.ZipFile(path, "w") as archive:
                    archive.writestr("document.json", json.dumps(data))
                    archive.writestr("preview.png", preview)
                with self.assertRaises(ValueError):
                    Document.load(path)
                with self.assertRaises(ValueError):
                    hub.project_preview(path, path.stat())
                with patch.object(editor, "error") as error, patch.object(editor, "confirm") as confirm:
                    editor.open(path)
                    error.assert_called_once()
                    confirm.assert_not_called()
                self.assertIs(editor.doc, original)
                self.assertTrue(editor.dirty())

    def test_merge_down_opacity(self):
        w = self.window()
        size = (32, 32)
        path = self.root / "merged-opacity.pattimage"
        for lower, upper in [(0, 100), (50, 100), (50, 37), (100, 50)]:
            with self.subTest(lower=lower, upper=upper):
                layers = (
                    Layer("Lower", Image.new("RGBA", size, "red"), opacity=lower),
                    Layer("Upper", Image.new("RGBA", (15, 15), "blue"), x=7, opacity=upper),
                )
                w.install_doc(Document(size, layers))
                expected = w.doc.render().tobytes()
                w.merge_down()
                self.assertEqual(len(w.doc.layers), 1)
                self.assertEqual(w.doc.render().tobytes(), expected)
                self.assertEqual(w.doc.layer.name, "Lower")
                w.history()
                self.assertEqual(w.doc.layers, layers)
                self.assertEqual(w.doc.render().tobytes(), expected)
                w.history(redo=True)
                w.doc.save(path)
                self.assertEqual(Document.load(path).render().tobytes(), expected)

    def test_reopen_during_save_confirmation(self):
        from PySide6.QtWidgets import QMessageBox

        path = self.root / "reopen.pattimage"
        Document((100, 100), [Layer("Start", self.sprite())]).save(path)
        w = self.window()
        w.error = self.fail
        w.open(path)
        w.change(x=12)
        with patch.object(QMessageBox, "question", return_value=QMessageBox.Save):
            w.open(path)
        self.assertEqual(w.doc.layer.x, 12)
        self.assertFalse(w.dirty())
        w.change(x=24)
        self.assertTrue(w.save())
        self.assertEqual(Document.load(path).layer.x, 24)
        w.change(x=36)
        with patch.object(QMessageBox, "question", return_value=QMessageBox.Discard):
            w.open(path)
        self.assertEqual(w.doc.layer.x, 24)

        def replace_during_prompt(*args):
            Document((100, 100), [Layer("External", self.sprite())]).save(path)
            return QMessageBox.Discard

        w.change(x=48)
        with (
            patch.object(QMessageBox, "question", side_effect=replace_during_prompt),
            patch.object(w, "error") as error,
        ):
            w.open(path)
            error.assert_called_once()
        self.assertEqual(w.doc.layer.x, 48)
        self.assertTrue(w.dirty())
        self.assertEqual(Document.load(path).layer.name, "External")

        unsaved = self.window()
        unsaved.error = self.fail
        unsaved.add(Layer("Unsaved", self.sprite()))
        with (
            patch.object(QMessageBox, "question", return_value=QMessageBox.Save),
            patch("Pattimage.QFileDialog.getSaveFileName", return_value=(str(path), "")),
        ):
            unsaved.open(path)
        self.assertEqual(unsaved.doc.layer.name, "Unsaved")
        self.assertEqual(Document.load(path).layer.name, "Unsaved")
        self.assertFalse(unsaved.dirty())

    def test_concurrent_save(self):
        path = self.root / "shared.pattimage"
        Document((100, 100), [Layer("Start", self.sprite())]).save(path)
        a, b = self.window(), self.window()
        a.open(path)
        b.open(path)
        a.change(x=12)
        b.change(x=40)
        self.assertTrue(a.save())
        with patch.object(b, "error") as error:
            self.assertFalse(b.save())
            self.assertIn("Save As", str(error.call_args.args[0]))
        self.assertEqual(Document.load(path).layer.x, 12)
        self.assertTrue(b.dirty())
        copy = self.root / "separate.pattimage"
        with patch("Pattimage.QFileDialog.getSaveFileName", return_value=(str(copy), "")):
            self.assertTrue(b.save(True))
        self.assertEqual(Document.load(copy).layer.x, 40)
        self.assertEqual(Document.load(path).layer.x, 12)

    def test_hub_previews_are_reused(self):
        path = self.root / "Preview-cache.pattimage"
        doc = Document((120, 80), [Layer("A", self.sprite())])
        doc.save(path)
        shared.remember(path)
        hub = self.window(Hub)
        hub.select(False)
        hub.search.setText("Preview-cache")
        self.assertTrue(hub.items.topLevelItem(0).text(1).endswith("1 layer"))
        with patch("PattiHub.zipfile.ZipFile", side_effect=AssertionError("preview reopened")):
            hub.search.setText("Preview-cache.pattimage")
            hub.refresh()
        doc.add(Layer("B", self.sprite()))
        doc.save(path)
        hub.refresh()
        self.assertIn("2 layers", hub.items.topLevelItem(0).text(1))

    def test_hub_grid(self):
        hub = self.window(Hub)
        hub.select(False)
        path = self.root / "Grid test.pattimage"
        Document((100, 100), [Layer("Avatar", self.sprite())]).save(path)
        shared.remember(path)
        hub.search.setText("Grid test")
        hub.views[1].click()
        self.assertEqual(hub.tiles.count(), 1)
        with patch("PattiHub.launch", return_value=True) as start:
            hub.tiles.itemActivated.emit(hub.tiles.item(0))
            start.assert_called_once_with(hub, "Pattimage", str(path.resolve()))
            hub.preset_buttons[-1].click()
            start.assert_called_with(hub, "Pattimage", "--preset", "Custom")
        hub.views[0].click()
        self.assertEqual(hub.items.topLevelItemCount(), 1)

    def test_hub(self):
        hub = self.window(Hub)
        hub.apps[0].click()
        self.assertIn(shared.RED, hub.styleSheet())
        hub.apps[1].click()
        self.assertIn(shared.GREEN, hub.styleSheet())
        p = self.root / "Test.pattimage"
        Document((80, 45), [Layer("A", self.sprite())]).save(p)
        shared.remember(p)
        reopened = self.window(Hub)
        self.assertFalse(reopened.video)
        reopened.search.setText("Test.pattimage")
        self.assertEqual(reopened.items.topLevelItemCount(), 1)
        self.assertFalse(shared.recent(True))
        self.assertTrue(p.exists())

    def test_styles_and_files(self):
        w = self.window()
        w.add(Layer("Test", self.sprite()))
        dialog = Styles(w, {}, lambda fx: None)
        dialog.add_effect("Outer Glow")
        spin = dialog.page.findChildren(QSpinBox)
        size = next(s for s in spin if s.value() == STYLES["Outer Glow"]["size"])
        size.setValue(10)
        self.assertEqual(dialog.values()["Outer Glow"]["size"], 10)
        dialog.duplicate()
        self.assertEqual(list(dialog.values()), ["Outer Glow", "Outer Glow #2"])
        dialog.names.item(1).setCheckState(Qt.Unchecked)
        self.assertIs(dialog.values()["Outer Glow #2"]["on"], False)
        dialog.move(-1)
        self.assertEqual(list(dialog.values()), ["Outer Glow #2", "Outer Glow"])
        dialog.clear_all()
        self.assertFalse(dialog.values())
        dialog.reject()
        self.assertFalse(w.doc.layer.effects)
        self.assertEqual(Text(w, Layer("T", text="Hello")).values()["text"], "Hello")
        self.assertEqual(New(w, "4K Artwork").w.value(), 3840)
        for mode in MODES:
            w.doc.update(blend=mode)
            w.doc.render()
        path = self.root / "safe.pattimage"
        w.doc.save(path)
        original = path.read_bytes()
        with (
            patch.object(Document, "load", side_effect=ValueError("invalid")),
            self.assertRaises(ValueError),
        ):
            w.doc.save(path)
        self.assertEqual(path.read_bytes(), original)
        broken = self.root / "bad.pattimage"
        with zipfile.ZipFile(broken, "w") as f:
            f.writestr("document.json", '{"version":99}')
        with self.assertRaises(ValueError):
            Document.load(broken)


if __name__ == "__main__":
    unittest.main(verbosity=2)
