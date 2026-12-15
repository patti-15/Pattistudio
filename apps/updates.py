"""Update check for Patti Hub and Pattimage (owner request 2026-12-16: every
app of the installation checks for updates when it opens).

The apps only check: when GitHub has a newer release they offer to open
Patti'studio, whose update window downloads, verifies (SHA-256) and installs
it and waits for open jobs and windows (DIST-001 / DIST-003). The check runs in
a background thread, sends no personal data and is skipped in development
copies (no version.txt next to the installation).
"""

import json
import re
import threading
import urllib.request

import shared
from PySide6.QtCore import QObject, Qt, QTimer, Signal
from PySide6.QtWidgets import QMessageBox

SOURCES = ("patti-15/pattistudio-releases", "patti-15/Pattistudio")
_TAG = re.compile(r"^v?(\d+(?:\.\d+){1,3})$")


def parse_version(text):
    """'v0.1.359' / '0.1.359' -> (0, 1, 359); anything else -> None."""
    match = _TAG.match((text or "").strip())
    return tuple(int(p) for p in match.group(1).split(".")) if match else None


def installed_version():
    """The installed version (the installer writes version.txt into the
    installation folder), or None in a development copy."""
    path = shared.ROOT.parent / "version.txt"
    try:
        return parse_version(path.read_text(encoding="utf-8-sig"))
    except OSError:
        return None


def fetch_release(source, timeout=15):
    request = urllib.request.Request(
        f"https://api.github.com/repos/{source}/releases/latest",
        headers={"Accept": "application/vnd.github+json", "User-Agent": "Pattistudio-updater"})
    with urllib.request.urlopen(request, timeout=timeout) as reply:
        return json.loads(reply.read(2_000_000).decode("utf-8"))


def newest(current, fetch=fetch_release, sources=SOURCES):
    """(version, page URL) of the newest release with a Setup.exe that is
    newer than `current`, else None. Unreachable sources are skipped."""
    best = None
    for source in sources:
        try:
            release = fetch(source)
        except (OSError, ValueError):
            continue
        version = parse_version(release.get("tag_name", ""))
        names = [a.get("name", "") for a in release.get("assets", [])]
        if not version or not any(n.lower().endswith("-setup.exe") for n in names):
            continue
        if version > current and (best is None or version > best[0]):
            best = (version, release.get("html_url", ""))
    return best


class Checker(QObject):
    found = Signal(object)

    def __init__(self, parent, current, fetch=fetch_release):
        super().__init__(parent)
        self.window = parent
        self.current = current
        self.fetch = fetch
        self.found.connect(self.offer, Qt.QueuedConnection)

    def start(self):
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        result = newest(self.current, self.fetch)
        if result:
            self.found.emit(result)

    def offer(self, result):
        version = ".".join(map(str, result[0]))
        box = QMessageBox(self.window)
        box.setIcon(QMessageBox.Information)
        box.setWindowTitle("Update available")
        box.setText(f"Patti'studio {version} is available.")
        box.setInformativeText(
            "Patti'studio opens its update window: it downloads and checks the update "
            "and installs it once your work is saved and the other windows are closed.")
        install = box.addButton("Update now", QMessageBox.AcceptRole)
        box.addButton("Later", QMessageBox.RejectRole)
        box.setModal(False)
        box.buttonClicked.connect(
            lambda b: shared.launch(self.window, "studio") if b is install else None)
        box.open()
        self.box = box


def check_later(window, delay_ms=1500):
    """Start the check shortly after `window` shows (installed copies only)."""
    current = installed_version()
    if not shared.FROZEN or current is None:
        return None
    checker = Checker(window, current)
    QTimer.singleShot(delay_ms, checker.start)
    return checker
