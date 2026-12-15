"""Buff & Nerf generator. Run python tests/ecosystem/test_generators.py."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import shiboken6
from pattimage.dialogs import BuffNerf
from pattimage.engine import Document, validate
from pattimage.generators import BAD, GOOD, Row, buff_nerf, change, describe
from PySide6.QtWidgets import QApplication


class Generators(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def test_change_rules(self):
        cd = change(12, 10, lower_is_better=True)  # shorter cooldown: a buff
        self.assertEqual((cd.direction, cd.good), ("down", True))
        self.assertEqual(describe(cd), "-16.7%")
        dmg = change(100, 120)
        self.assertEqual((dmg.direction, dmg.good, describe(dmg)), ("up", True, "+20%"))
        nerf = change(50, 40)
        self.assertEqual((nerf.direction, nerf.good), ("down", False))
        new = change(0, 15)  # no valid percentage from zero
        self.assertIsNone(new.percent)
        self.assertEqual(describe(new), "NEW")
        same = change(5, 5)
        self.assertEqual((same.direction, same.good, describe(same)), ("same", None, "±0%"))

    def test_layers_are_editable(self):
        rows = [Row("Cooldown", 12, 10, "s", True), Row("Shield", 50, 40)]
        layers = buff_nerf(rows, subtitle="UPDATE 12.4")
        for layer in layers:
            validate(layer)
        names = [layer.name for layer in layers]
        self.assertIn("Cooldown change", names)
        change_text = {lay.name: lay for lay in layers}
        self.assertEqual(change_text["Cooldown change"].text, "-16.7%")
        self.assertEqual(change_text["Cooldown change"].color, GOOD)
        self.assertEqual(change_text["Shield change"].color, BAD)
        self.assertIsNone(change_text["Cooldown values"].image)  # text stays text
        Document((1280, 720), layers).render()

    def test_dialog_rows(self):
        dlg = BuffNerf(None)
        dlg.add_row("Bleed", 0, 15, "%", False)
        rows = dlg.rows()
        self.assertEqual([r.skill for r in rows], ["Cooldown", "Damage", "Bleed"])
        self.assertTrue(rows[0].lower_is_better)
        self.assertEqual((rows[2].old, rows[2].new, rows[2].unit), (0, 15, "%"))
        shiboken6.delete(dlg)  # while Qt is up; see test_amplify


if __name__ == "__main__":
    unittest.main(verbosity=2)
