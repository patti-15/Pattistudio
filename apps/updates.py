"""The installed Patti Hub owns update checks, verified downloads and setup."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import threading
import time
import urllib.request
from dataclasses import dataclass

import psutil
from PySide6.QtCore import QLockFile, QObject, Qt, QTimer, Signal
from PySide6.QtNetwork import QLocalServer, QLocalSocket
from PySide6.QtWidgets import (
    QApplication, QDialog, QHBoxLayout, QLabel, QProgressBar, QPushButton,
    QTextBrowser, QVBoxLayout,
)

import shared

SOURCES = ("patti-15/pattistudio-releases", "patti-15/Pattistudio")
CACHE = shared.LOCAL / "PattiCreative" / "Updates"


def parse_version(text):
    match = re.fullmatch(r"v?(\d{1,9}(?:\.\d{1,9}){1,3})", (text or "").strip())
    return tuple(map(int, match[1].split("."))) if match else None


def installed_version():
    try:
        return parse_version((shared.ROOT.parent / "version.txt").read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        return None


def version_text(version):
    return ".".join(map(str, version))


def request(url):
    req = urllib.request.Request(url, headers={"User-Agent": "PattiHub-updater"})
    return urllib.request.urlopen(req, timeout=20)


def fetch_release(source):
    with request(f"https://api.github.com/repos/{source}/releases/latest") as reply:
        return json.loads(reply.read(2_000_000))


@dataclass(frozen=True)
class Release:
    version: tuple
    source: str
    size: int
    notes: str
    digest: str = ""

    @property
    def filename(self):
        return f"Pattistudio-{version_text(self.version)}-Setup.exe"

    @property
    def url(self):
        if self.source not in SOURCES:
            raise ValueError("Unknown release source.")
        return f"https://github.com/{self.source}/releases/download/v{version_text(self.version)}/{self.filename}"


def newest(current, fetch=fetch_release, sources=SOURCES):
    best = None
    valid = False
    for source in sources:
        try:
            data = fetch(source)
            tag = data.get("tag_name")
            version = parse_version(tag)
            if not version or tag != "v" + version_text(version) or data.get("draft") or data.get("prerelease"):
                continue
            assets = {a["name"]: a for a in data["assets"]}
            name = f"Pattistudio-{version_text(version)}-Setup.exe"
            size = int(assets[name]["size"])
            if size <= 0 or name + ".sha256" not in assets:
                continue
            valid = True
            if version > current and (best is None or version > best.version):
                best = Release(version, source, size, data.get("body") or "", assets[name].get("digest") or "")
        except (OSError, ValueError, KeyError, TypeError, AttributeError):
            continue
    if not valid:
        raise OSError("No complete release could be reached. Check your connection and try again.")
    return best


def download(release, folder, report, cancelled, opener=request):
    with opener(release.url + ".sha256") as response:
        expected, name = response.read(512).decode("ascii").strip().split()
    expected = expected.lower()
    if (not re.fullmatch("[0-9a-f]{64}", expected) or name.lstrip("*") != release.filename
            or release.digest and release.digest != "sha256:" + expected):
        raise ValueError("The release checksum is invalid.")
    partial = folder / (release.filename + ".part")
    final = folder / release.filename
    digest = hashlib.sha256()
    size = 0
    partial.unlink(missing_ok=True)
    try:
        with opener(release.url) as response, partial.open("xb") as output:
            while chunk := response.read(512 * 1024):
                if cancelled.is_set():
                    raise InterruptedError("Download cancelled.")
                size += len(chunk)
                if size > release.size:
                    raise ValueError("Unexpected installer size.")
                digest.update(chunk)
                output.write(chunk)
                report(size, release.size)
        if size != release.size or digest.hexdigest() != expected:
            raise ValueError("The installer did not pass verification. Please try again.")
        partial.replace(final)
        return final, expected
    finally:
        partial.unlink(missing_ok=True)


def busy_programs(root, processes=None):
    """Ignore other installations. Include children such as melt, FFmpeg and Deno."""
    if processes is None:
        processes = psutil.process_iter(["pid", "exe", "name"])
    names = set()
    for process in processes:
        info = process.info
        if info["pid"] == os.getpid():
            continue
        path = info["exe"]
        if path and Path(path).is_relative_to(root):
            names.add(Path(path).name)
        elif not path and (info["name"] or "").lower() in {
            "pattistudio.exe", "pattimage.exe", "patticonvertor.exe", "pattihub.exe",
            "melt.exe", "ffmpeg.exe", "ffprobe.exe",
        }:
            names.add(info["name"])
    return sorted(names)


def start_setup(path):
    # Do not let Restart Manager close a program opened during the final check.
    subprocess.Popen([str(path), "/SILENT", "/SP-", "/NORESTART", "/NOCLOSEAPPLICATIONS",
                      "/RELAUNCH"], cwd=path.parent)


class Updater(QObject):
    checked = Signal(object, str)
    progress = Signal(int, int)
    downloaded = Signal(object, str)

    def __init__(self, hub, enabled=True):
        super().__init__(hub)
        self.hub = hub
        self.enabled = enabled
        self.state = "idle"
        self.timer = QTimer(self, interval=2500)
        self.timer.timeout.connect(self.install_when_idle)
        self.checked.connect(self.offer, Qt.QueuedConnection)
        self.downloaded.connect(self.ready, Qt.QueuedConnection)
        self.progress.connect(self.report, Qt.QueuedConnection)
        self.dialog = QDialog(hub)
        self.dialog.setWindowModality(Qt.WindowModal)
        self.dialog.setWindowTitle("Patti Hub  •  Updates")
        self.dialog.setMinimumWidth(470)
        self.dialog.rejected.connect(self.dismiss)
        layout = QVBoxLayout(self.dialog)
        layout.setContentsMargins(22, 20, 22, 18)
        layout.setSpacing(14)
        self.title = QLabel()
        self.title.setStyleSheet("font-size:19px;font-weight:600")
        self.message = QLabel()
        self.message.setTextFormat(Qt.PlainText)
        self.message.setWordWrap(True)
        self.notes = QTextBrowser()
        self.notes.setOpenLinks(False)
        self.notes.setMaximumHeight(235)
        self.bar = QProgressBar()
        for widget in (self.title, self.message, self.notes, self.bar):
            layout.addWidget(widget)
        row = QHBoxLayout()
        row.addStretch()
        self.later = QPushButton("Later")
        self.later.clicked.connect(self.dialog.reject)
        self.primary = QPushButton("Update now")
        self.primary.clicked.connect(self.begin)
        row.addWidget(self.later)
        row.addWidget(self.primary)
        layout.addLayout(row)

    def present(self, title, text, action=False, progress=False):
        self.title.setText(title)
        self.message.setText(text)
        self.notes.setVisible(action)
        self.primary.setVisible(action)
        self.bar.setVisible(progress)
        self.later.setText("Cancel" if progress else "Later" if action or self.state == "waiting" else "Close")
        already_visible = self.dialog.isVisible()
        self.dialog.adjustSize()
        self.dialog.show()
        if not already_visible or action or progress:
            self.dialog.raise_()
            self.dialog.activateWindow()

    def check(self, manual=False):
        if not self.enabled:
            if manual:
                self.present("Updates unavailable", "Close other Hub windows and restart Patti Hub.")
            return
        if self.state != "idle":
            if manual:
                if self.state == "checking":
                    self.manual = True
                    self.present("Checking for updates…", "Contacting GitHub.")
                else:
                    self.dialog.show()
                    self.dialog.raise_()
            return
        current = installed_version()
        if not shared.FROZEN or current is None or not (shared.ROOT.parent / "unins000.exe").is_file():
            if manual:
                self.present("Updates unavailable", "Use an installed copy of Patti Hub to check for updates.")
            elif not self.hub.isVisible():
                QApplication.quit()
            return
        self.current = current
        # Only clean up the installation package for the version now on disk.
        try:
            (CACHE / f"Pattistudio-{version_text(current)}-Setup.exe").unlink(missing_ok=True)
        except OSError:
            pass
        self.state = "checking"
        self.manual = manual
        if manual:
            self.present("Checking for updates…", "Contacting GitHub.")

        def lookup():
            try:
                result = newest(current)
            except Exception as exc:
                self.checked.emit(None, str(exc))
            else:
                self.checked.emit(result, "")

        threading.Thread(target=lookup, daemon=True).start()

    def offer(self, release, error):
        if self.state == "dismissed":
            self.state = "idle"
            return
        self.state = "idle"
        if not release:
            if self.manual:
                self.present("Could not check for updates" if error else "You're up to date",
                             error or f"Installed version  {version_text(self.current)}")
            elif not self.hub.isVisible():
                QApplication.quit()
            return
        self.release = release
        self.state = "offered"
        self.notes.setPlainText(re.sub(r"(?m)^#+\s+", "", release.notes).strip())
        self.present(f"Patti Hub  •  Update {version_text(release.version)}",
                     f"Installed  {version_text(self.current)}    •    Download  {release.size/1e6:.1f} MB\n"
                     "Patti Hub will update the suite after you save and close the other apps.", action=True)

    def begin(self):
        if self.state != "offered":
            return
        self.hub.show()
        self.hub.raise_()
        self.state = "downloading"
        self.cancelled = threading.Event()
        self.bar.setValue(0)
        self.present("Downloading update", "Downloading and checking the installer…", progress=True)
        try:
            CACHE.mkdir(parents=True, exist_ok=True)
        except OSError as exc:
            self.failure(str(exc))
            return

        def transfer():
            try:
                result = download(self.release, CACHE, self.progress.emit, self.cancelled)
            except Exception as exc:
                self.downloaded.emit(None, str(exc))
            else:
                self.downloaded.emit(result, "")

        threading.Thread(target=transfer, daemon=True).start()

    def report(self, size, total):
        self.bar.setValue(size * 100 // total)
        self.message.setText(f"{size/1e6:.1f} MB  /  {total/1e6:.1f} MB")

    def ready(self, result, error):
        if self.cancelled.is_set():
            self.clear()
        elif error:
            self.failure(error)
        else:
            self.state = "waiting"
            self.result = result
            self.install_when_idle()

    def install_when_idle(self):
        if self.state != "waiting":
            return
        try:
            busy = busy_programs(shared.ROOT.parent)
            if busy:
                self.present("Ready to install",
                             "Save your work and close these apps after jobs finish:\n"
                             + ", ".join(busy) + "\n\nInstallation will start automatically. No apps will be closed by Hub.")
                self.timer.start()
                return
            self.timer.stop()
            path, expected = self.result
            with path.open("rb") as f:
                if hashlib.file_digest(f, "sha256").hexdigest() != expected:
                    raise ValueError("The downloaded file changed. Please try again.")
            if installed_version() != self.current:
                raise ValueError("The installed version changed. Check again.")
            start_setup(path)
        except (OSError, ValueError, psutil.Error) as exc:
            self.failure(str(exc))
            return
        self.state = "installing"
        QApplication.quit()

    def clear(self):
        self.timer.stop()
        if self.state in ("downloading", "waiting"):
            try:
                (CACHE / self.release.filename).unlink(missing_ok=True)
            except OSError:
                pass
        self.state = "idle"

    def failure(self, error):
        self.clear()
        self.present("Update could not finish", error)

    def dismiss(self):
        if self.state == "downloading":
            self.cancelled.set()
        elif self.state == "checking":
            self.state = "dismissed"
        else:
            self.clear()
        if not self.hub.isVisible():
            QApplication.quit()


def run_hub(app, factory, quiet):
    """Forward launches to the same installation. Only a normal launch shows Home."""
    key = hashlib.sha256(str(shared.ROOT).casefold().encode()).hexdigest()[:24]
    name = "PattiHub-" + key
    server = QLocalServer()
    server.setSocketOptions(QLocalServer.UserAccessOption)
    enabled = True
    if shared.FROZEN:
        try:
            CACHE.mkdir(parents=True, exist_ok=True)
            lock = QLockFile(str(CACHE / (name + ".lock")))
            lock.setStaleLockTime(0)
            enabled = lock.tryLock(0)
        except OSError:
            enabled = False
        if enabled:
            server.listen(name)
        elif forward(name, quiet) == 0 or quiet:
            return 0

    hub = factory()
    hub.updater = Updater(hub, enabled)

    def receive():
        connection = server.nextPendingConnection()

        def read():
            command = bytes(connection.readAll())
            if command == b"show":
                hub.showNormal()
                hub.raise_()
                hub.activateWindow()
            elif command == b"check":
                hub.updater.check()
            connection.deleteLater()

        connection.readyRead.connect(read)
        if connection.bytesAvailable():
            read()

    server.newConnection.connect(receive)
    if not quiet:
        hub.show()
    QTimer.singleShot(0 if quiet else 1500, hub.updater.check)
    return app.exec()


def forward(name, quiet):
    for _ in range(10):
        socket = QLocalSocket()
        socket.connectToServer(name)
        if socket.waitForConnected(500):
            socket.write(b"check" if quiet else b"show")
            socket.flush()
            socket.waitForBytesWritten(500)
            return 0
        time.sleep(0.05)
    return 1
