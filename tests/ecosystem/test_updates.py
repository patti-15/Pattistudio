"""Update check of Patti Hub and Pattimage. Run python tests/ecosystem/test_updates.py."""

import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import shared
import shiboken6
import updates
from PySide6.QtWidgets import QApplication, QWidget


def release(tag, setup=True):
    assets = [{"name": f"Pattistudio-{tag.lstrip('v')}-Setup.exe"}] if setup else []
    return {"tag_name": tag, "assets": assets, "html_url": f"https://example.invalid/{tag}"}


class Updates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def test_versions(self):
        self.assertEqual(updates.parse_version("v0.1.359"), (0, 1, 359))
        self.assertEqual(updates.parse_version("0.1.360\n"), (0, 1, 360))
        self.assertIsNone(updates.parse_version("26.12.09-dev"))
        self.assertIsNone(updates.parse_version(""))
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder) / "PattiCreative"
            root.mkdir()
            with patch.object(shared, "ROOT", root):
                self.assertIsNone(updates.installed_version())  # development copy
                (Path(folder) / "version.txt").write_text("﻿0.1.357", encoding="utf-8")
                self.assertEqual(updates.installed_version(), (0, 1, 357))

    def test_newest(self):
        answers = {"a/releases": release("v0.1.360"), "a/source": release("v0.1.361", setup=False)}

        def fetch(source):
            if source == "a/down":
                raise OSError("offline")
            return answers[source]

        sources = ("a/down", "a/releases", "a/source")
        self.assertEqual(updates.newest((0, 1, 357), fetch, sources)[0], (0, 1, 360))
        self.assertIsNone(updates.newest((0, 1, 360), fetch, sources))  # up to date
        self.assertIsNone(updates.newest((0, 1, 357), fetch, ("a/down",)))  # offline: quiet

    def test_offer_opens_studio(self):
        window = QWidget()
        checker = updates.Checker(window, (0, 1, 1), fetch=lambda s: release("v0.1.400"))
        with patch.object(shared, "launch", return_value=True) as launch:
            checker.offer(((0, 1, 400), ""))
            self.assertIn("0.1.400", checker.box.text())
            buttons = [b for b in checker.box.buttons() if b.text() == "Update now"]
            buttons[0].click()
            launch.assert_called_once_with(window, "studio")
        checker.box.close()
        # Not installed (development copy): no check at all.
        self.assertIsNone(updates.check_later(window))
        shiboken6.delete(window)

    def test_check_runs_in_background(self):
        window = QWidget()
        checker = updates.Checker(window, (0, 1, 1), fetch=lambda s: release("v0.1.401"))
        seen = []
        checker.offer = lambda result: seen.append(result)
        checker.found.disconnect()
        checker.found.connect(checker.offer)
        checker._run()
        self.assertEqual(seen[0][0], (0, 1, 401))
        shiboken6.delete(window)


if __name__ == "__main__":
    unittest.main(verbosity=2)
