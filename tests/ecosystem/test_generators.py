"""Buff & Nerf generator. Run python tests/ecosystem/test_generators.py."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import shiboken6
from pattimage.dialogs import Bracket, BuffNerf
from pattimage.engine import Document, validate
from pattimage.generators import (
    BAD,
    GOOD,
    Row,
    bracket,
    bracket_rounds,
    buff_nerf,
    change,
    describe,
    parse_score,
    reframe,
)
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

    def test_reframe_to_shorts(self):
        from pattimage.engine import Layer, new_effect
        from PIL import Image

        size = (1280, 720)
        layers = (Layer("Bg", Image.new("RGBA", size, "#204060")),
                  Layer("Title", text="BUFF", size=100, x=100, y=50, fit_width=600,
                        effects={"Outer Glow": new_effect("Outer Glow")}))
        doc = Document(size, layers)
        out = reframe(doc.layers, size, (1080, 1920), doc.render())
        self.assertEqual(out[0].name, "Background (blurred copy)")
        self.assertEqual(out[0].image.size, (1080, 1920))
        bg, title = out[1], out[2]
        k = 1080 / 1280
        self.assertEqual((bg.width, bg.height), (1080, round(720 * k)))
        self.assertEqual(bg.y, round((1920 - 720 * k) / 2))
        self.assertEqual(title.text, "BUFF")  # still editable text
        self.assertEqual(title.size, round(100 * k))
        self.assertEqual(title.fit_width, round(600 * k))
        self.assertEqual(title.effects["Outer Glow"]["size"], max(1, round(new_effect("Outer Glow")["size"] * k)))
        for layer in out:
            validate(layer)
        # Same shape: nothing added, nothing moved.
        same = reframe(doc.layers, size, size, doc.render())
        self.assertEqual(len(same), 2)
        self.assertEqual((same[1].x, same[1].y, same[1].size), (100, 50, 100))

    def test_bracket(self):
        self.assertEqual(parse_score("2-1"), (2, 1))
        self.assertEqual(parse_score(" 3:2 ", 5), (3, 2))
        self.assertEqual(parse_score(""), (None, None))
        for bad in ("3-0", "2-2", "two-one", "21"):
            with self.assertRaises(ValueError):
                parse_score(bad)
        players = ["A", "B", "C", "D", "E", "F", "G", "H"]
        rounds = bracket_rounds(players, ["2-1", "0-2", "2-0", "1-2", "2-1"], 3)
        self.assertEqual([len(r) for r in rounds], [4, 2, 1])
        self.assertEqual([m.winner for m in rounds[0]], ["A", "D", "E", "H"])
        self.assertEqual((rounds[1][0].a, rounds[1][0].b, rounds[1][0].winner), ("A", "D", "A"))
        self.assertEqual((rounds[1][1].a, rounds[1][1].b), ("E", "H"))
        self.assertIsNone(rounds[2][0].winner)
        self.assertEqual(rounds[2][0].b, "TBD")
        # Three players: the odd one gets a bye and goes through.
        three = bracket_rounds(["A", "B", "C"], [], 5)
        self.assertEqual(three[0][1].b, "BYE")
        self.assertEqual(three[1][0].b, "C")
        with self.assertRaises(ValueError):
            bracket_rounds(["A"] * 9)
        layers = bracket(players, ["2-1"] * 7, 3)
        names = [layer.name for layer in layers]
        self.assertIn("Champion", names)
        champion = next(layer for layer in layers if layer.name == "Champion")
        self.assertEqual(champion.text, "A")  # 2-1 everywhere: the top player wins
        doc = Document((1280, 720), layers)
        for layer in doc.layers:
            validate(layer)
        self.assertEqual(doc.render().size, (1280, 720))
        dlg = Bracket(None)
        dlg.scores.setPlainText("2-1\n\n0-2")
        p, scores, best_of, title = dlg.values()
        self.assertEqual((len(p), scores, best_of, title), (4, ["2-1", "", "0-2"], 3, "TOURNAMENT"))
        shiboken6.delete(dlg)


if __name__ == "__main__":
    unittest.main(verbosity=2)
