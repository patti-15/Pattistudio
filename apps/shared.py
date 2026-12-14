"""Shared desktop conventions. No writes to Patti'studio settings."""

import os
import subprocess
import sys
from pathlib import Path

from PySide6.QtCore import QPoint, QSettings, Qt
from PySide6.QtGui import QColor, QIcon, QPainter, QPen, QPixmap, QPolygon
from PySide6.QtWidgets import (
    QColorDialog,
    QComboBox,
    QMessageBox,
    QPushButton,
    QSpinBox,
)

FROZEN = getattr(sys, "frozen", False)
ROOT = Path(sys.executable if FROZEN else __file__).resolve().parent
LOCAL = Path(os.getenv("LOCALAPPDATA", Path.home() / "AppData/Local"))
PRESETS = {
    "YouTube Thumbnail": (1280, 720),
    "Full HD Thumbnail": (1920, 1080),
    "4K Artwork": (3840, 2160),
    "YouTube Banner": (2560, 1440),
    "Profile Image": (1080, 1080),
    "Square Post": (1080, 1080),
    "Vertical Story": (1080, 1920),
}
RED, GREEN = "#e71940", "#20c76a"


def prefs():
    return QSettings(str(LOCAL / "PattiCreative" / "Hub.ini"), QSettings.IniFormat)


def recent(video):
    key = "video" if video else "image"
    values = prefs().value(key, [], type=list)
    if video:
        file = LOCAL / "Pattistudio" / "pattistudio" / "recent.ini"
        if file.is_file():
            values += QSettings(str(file), QSettings.IniFormat).value(
                "recent", [], type=list
            )
    suffix = ".mlt" if video else ".pattimage"
    return list(
        dict.fromkeys(
            str(Path(v))
            for v in values
            if isinstance(v, str)
            and v.lower().endswith(suffix)
            and str(Path(v)) not in prefs().value("hidden", [], type=list)
        )
    )


def remember(path, video=False):
    p = str(Path(path).resolve())
    settings = prefs()
    settings.setValue(
        "hidden", [v for v in settings.value("hidden", [], type=list) if v != p]
    )
    settings.setValue(
        "video" if video else "image", [p] + [v for v in recent(video) if v != p][:99]
    )


def studio():
    sibling = ROOT.parent / "bin" / "pattistudio.exe"
    if FROZEN and sibling.is_file() and not prefs().value("studio"):
        return sibling
    default = LOCAL / "Programs" / "Pattistudio" / "bin" / "pattistudio.exe"
    return Path(prefs().value("studio", str(default)))


def program(name):
    if name == "studio":
        return studio(), []
    return (
        (ROOT / (name + ".exe"), [])
        if FROZEN
        else (Path(sys.executable), [str(ROOT / (name + ".py"))])
    )


def launch(parent, name, *args):
    exe, prefix = program(name)
    if exe.is_file() and (not prefix or Path(prefix[0]).is_file()):
        reset_dll = FROZEN and os.name == "nt"
        env = os.environ.copy()
        if FROZEN:
            env["PYINSTALLER_RESET_ENVIRONMENT"] = "1"
            for key in (
                "QT_PLUGIN_PATH",
                "QML2_IMPORT_PATH",
                "QT_QPA_PLATFORM_PLUGIN_PATH",
            ):
                env.pop(key, None)
        try:
            if reset_dll:
                from ctypes import windll

                windll.kernel32.SetDllDirectoryW(None)
            subprocess.Popen(
                [str(exe), *prefix, *map(str, args)],
                cwd=exe.parent,
                env=env,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            return True
        except OSError as exc:
            QMessageBox.warning(parent, "Launch failed", str(exc))
            return False
        finally:
            if reset_dll:
                windll.kernel32.SetDllDirectoryW(str(sys._MEIPASS))
    QMessageBox.warning(
        parent,
        "Launch failed",
        f"Could not start {name}. Check the application location.\n{exe}",
    )
    return False


def button(label, fn, kind=""):
    b = QPushButton(label)
    b.setObjectName(kind)
    b.clicked.connect(lambda checked=False: fn())
    return b


def number(value, lo=0, hi=100):
    b = QSpinBox()
    b.setRange(lo, hi)
    b.setValue(value)
    b.setKeyboardTracking(False)
    return b


def choices(values, value=None):
    b = QComboBox()
    b.addItems(list(values))
    if value is not None:
        b.setCurrentText(value)
    return b


def color_button(color, changed=lambda: None):
    def pick():
        selected = QColorDialog.getColor(QColor(b.text()), b)
        if selected.isValid():
            update(selected.name())
            changed()

    def update(s):
        b.setText(s)
        b.setStyleSheet(f"border-left:18px solid {s}")

    b = button("", pick)
    update(color)
    return b


def icon(video=False):
    if video and studio().is_file():
        from PySide6.QtCore import QFileInfo
        from PySide6.QtWidgets import QFileIconProvider

        return QFileIconProvider().icon(QFileInfo(str(studio())))
    pix = QPixmap(64, 64)
    pix.fill(Qt.transparent)
    with QPainter(pix) as p:
        p.setRenderHint(QPainter.Antialiasing)
        p.setBrush(QColor("#101414"))
        p.setPen(QPen(QColor(RED if video else GREEN), 3))
        p.drawRoundedRect(3, 3, 58, 58, 13, 13)
        if video:
            p.drawPolygon(QPolygon([QPoint(24, 16), QPoint(48, 32), QPoint(24, 48)]))
        else:
            for y in (38, 31, 24):
                p.drawPolygon(
                    QPolygon(
                        [
                            QPoint(13, y),
                            QPoint(32, y - 10),
                            QPoint(51, y),
                            QPoint(32, y + 10),
                        ]
                    )
                )
    return QIcon(pix)


def theme(accent=GREEN):
    return """
    QWidget { color:#f2f2f4; background:#18181b; font: 10pt 'Segoe UI'; }
    QMainWindow, QGraphicsView, QWidget#rail {background:#111113;}
    QMenuBar,QMenu,QToolBar,QStatusBar {padding:3px; border:0;}
    QMenu::item {padding:6px 24px;}
    QPushButton,QToolButton,QLineEdit,QComboBox,QSpinBox,QPlainTextEdit {
        background:#232327; padding:5px 8px; border:1px solid #323239; border-radius:4px;}
    QPushButton:hover,QToolButton:hover,QMenu::item:selected,QMenuBar::item:selected {background:#36363d;}
    QPushButton#primary,QToolButton:checked,QPushButton:checked {background:ACCENT;
        color:INK; font-weight:600; border-color:ACCENT;}
    QLineEdit:focus,QSpinBox:focus,QComboBox:focus {border-color:ACCENT;}
    QLabel#title {font-size:21pt;font-weight:650;}
    QLabel#muted {color:#a7a7b1;}
    QListWidget,QTreeWidget,QScrollArea,QGraphicsView {border:0;}
    QListWidget::item,QTreeWidget::item {padding:6px;border-bottom:1px solid #29292f;}
    QListWidget::item:selected,QTreeWidget::item:selected {color:#ffffff;background:#303037;border-left:3px solid ACCENT;}
    QListWidget,QTreeWidget {selection-color:#ffffff;selection-background-color:#303037;}
    QLabel,QCheckBox {background:transparent;}
    QHeaderView::section {background:#212125;color:#bcbcc5;padding:6px;border:0;}
    QSplitter::handle {background:#2b2b30;}
    QToolTip {background:#24242a;color:white;}
    QWidget:disabled {color:#77777e;}
    """.replace("ACCENT", accent).replace(
        "INK", "#0c2117" if accent == GREEN else "white"
    )
