"""Shared desktop conventions. No writes to Patti'studio settings."""

import os
import subprocess
import sys
from functools import lru_cache
from pathlib import Path

from PySide6.QtCore import QSettings, QSize, Qt
from PySide6.QtGui import QColor, QIcon, QPainter, QPixmap
from PySide6.QtSvg import QSvgRenderer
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
    settings = prefs()
    values = settings.value(key, [], type=list)
    hidden = set(settings.value("hidden", [], type=list))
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
            and str(Path(v)) not in hidden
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


def request_hub_check(window):
    """Ask the installed Hub to check quietly. Development copies stay offline."""
    from PySide6.QtCore import QTimer

    if FROZEN and (ROOT.parent / "version.txt").is_file() and (ROOT / "PattiHub.exe").is_file():
        QTimer.singleShot(1500, window, lambda: launch(window, "PattiHub", "--check-updates"))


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


# Owner-supplied artwork is kept intact. Paint just the badge in compact controls.
ASSETS = Path(getattr(sys, "_MEIPASS", Path(__file__).parent))
LUCIDE = ASSETS / "lucide" if FROZEN else ASSETS.parent / "assets/icons/lucide"


def desktop_identity(name):
    if os.name == "nt":
        from ctypes import windll

        windll.shell32.SetCurrentProcessExplicitAppUserModelID("PattiCreative." + name)


@lru_cache
def logo(name="Pattimage"):
    source = ASSETS / "brand" / (name + ".png")
    if name == "Studio":
        source = (
            ASSETS / "brand" if FROZEN else ASSETS.parent / "app/icons"
        ) / "pattistudio-logo-256.png"
    pix = QPixmap(str(source))
    if name == "PattiConvertor":
        return pix
    if name == "Studio":
        return pix
    side = round(pix.width() * 0.692)
    return pix.copy((pix.width() - side) // 2, (pix.height() - side) // 2, side, side)


@lru_cache
def icon(video=False):
    return QIcon(logo("Studio" if video else "Pattimage"))


EXTRA = {
    "box": '<rect x="3" y="3" width="18" height="18" rx="2" stroke-dasharray="4 3"/>',
    "ellipse": '<ellipse cx="12" cy="12" rx="10" ry="8"/>',
    "lasso": '<path d="M7 17C-4 8 10 1 16 4S25 18 10 18Q2 22 8 15L12 22"/>',
    "polygon": '<path d="M2 12L7 3H17L22 12L17 21H7Z"/>',
    "wand": '<path d="M3 19L16 6L19 9L6 22ZM13 9L16 12M5 4V8M3 6H7M18 15V19M16 17H20M12 2V4"/>',
    "crop": '<path d="M5 2V19H22M2 5H19V22"/>',
    "brush": '<path d="M8 14L19 3Q23 1 21 5L11 17ZM8 14Q5 13 4 17L2 21Q11 22 11 17"/>',
    "home": '<path d="M2 11L12 2L22 11M5 9V21H10V14H14V21H19V9"/>',
    "exit": '<path d="M14 3H21V10M21 3L10 14M10 5H4V20H19V14"/>',
    "mask": '<rect x="2" y="4" width="20" height="16" rx="2"/><circle cx="12" cy="12" r="5"/>',
    "phone": '<rect x="6" y="2" width="12" height="20" rx="2"/><path d="M11 19H13"/>',
    "user": '<circle cx="12" cy="7" r="5"/><path d="M3 21Q3 14 12 14T21 21Z"/>',
    "video": '<rect x="1" y="4" width="22" height="16" rx="4"/><path d="M10 9L15 12L10 15Z" fill="currentColor"/>',
    "flip": '<path d="M12 2V22M3 6L9 18H3ZM21 6L15 18H21Z"/>',
    "vertical": '<path d="M2 12H22M6 3L18 9V3ZM6 21L18 15V21Z"/>',
    "gradient": '<rect x="2" y="4" width="20" height="16" rx="2"/><path d="M6 4V20M10 4V20" stroke-opacity=".8"/><path d="M14 4V20" stroke-opacity=".45"/><path d="M18 4V20" stroke-opacity=".2"/>',
    "bucket": '<path d="M4 11L11 4L19 12L12 19Z"/><path d="M8 7L4 3"/><path d="M20 15Q23 19 20.5 20.5Q18 19 20 15Z" fill="currentColor"/>',
    "heal": '<rect x="3" y="8" width="18" height="8" rx="4" transform="rotate(-45 12 12)"/><path d="M10 12H14M12 10V14"/>',
    "clone": '<path d="M9 3H15V8L19 10V14H5V10L9 8Z"/><path d="M4 18H20V21H4Z"/>',
    "retouch": '<circle cx="9" cy="9" r="6"/><path d="M13.5 13.5L21 21"/><path d="M9 3V15" stroke-dasharray="2 2"/>',
}


@lru_cache(maxsize=140)
def glyph(name, color="#e4e7eb"):
    if name in EXTRA:
        data = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" stroke="currentColor" stroke-width="1.65" stroke-linejoin="round" stroke-linecap="round" fill="none">{EXTRA[name]}</svg>'
    else:
        data = (LUCIDE / (name + ".svg")).read_text(encoding="utf8")
    renderer = QSvgRenderer(data.replace("currentColor", color).encode())
    pix = QPixmap(64, 64)
    pix.fill(Qt.transparent)
    with QPainter(pix) as p:
        renderer.render(p)
    return QIcon(pix)


def action_button(name, tip, fn, label="", size=18):
    b = button(label, fn)
    b.setIcon(glyph(name))
    b.setIconSize(QSize(size, size))
    b.setToolTip(tip)
    b.setAccessibleName(tip)
    return b


def theme(accent=GREEN):
    return """
    QWidget {color:#f2f3f5;background:#101114;font:10pt 'Segoe UI';}
    QWidget#rail {background:#0c0d11;border-right:1px solid #25262a;}
    QLabel,QCheckBox,QToolBar,QStatusBar,QMenuBar,QMenuBar::item,QToolButton,QSplitter {background:transparent;}
    QMenuBar {padding:5px;border-bottom:1px solid #303438;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #151819,stop:.68 #111515,stop:.86 #154529,stop:1 #111515);}
    QMenuBar::item {padding:5px 13px;font-size:11pt;}
    QMenu,QDialog {background:#191b20;}
    QMenu::item {padding:7px 28px;}
    QMenu::item:selected,QMenuBar::item:selected {background:#31363b;}
    QToolBar,QStatusBar {padding:3px; border:0;spacing:6px;}
    QStatusBar {border-top:1px solid #303838;background:#191d1f;}
    QPushButton,QToolButton,QLineEdit,QComboBox,QSpinBox,QPlainTextEdit {
      background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #23252a,stop:1 #191b1f);
      padding:5px 9px;border:1px solid #373a40;border-radius:6px;}
    QLineEdit,QComboBox,QSpinBox {background:#14171a;selection-background-color:#176337;}
    QComboBox QAbstractItemView {background:#212327;selection-background-color:#394144;}
    QPushButton:hover,QToolButton:hover {background:#303439;border-color:#565b61;}
    QPushButton:checked,QToolButton:checked,QPushButton#primary {border:1px solid ACCENT;background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #11532c,stop:1 #152b22);}
    QPushButton#tool {border:1px solid transparent;background:transparent;padding:3px;}
    QPushButton#tool:hover {background:#313638;}
    QPushButton#tool:checked {background:#15432a;border-color:#1ae967;}
    QLineEdit:focus,QSpinBox:focus,QComboBox:focus {border-color:ACCENT;}
    QLabel#muted {color:#a7a7b1;}
    QTabWidget::pane,QWidget#panel,QListWidget,QTreeWidget {border:1px solid #35383d;border-radius:9px;background:#191c1f;}
    QTabWidget::pane {border-top-left-radius:0;}
    QTabBar::tab {background:#14181a;color:#c4c6c8;padding:8px 12px;border-bottom:2px solid #303436;}
    QTabBar::tab:selected {color:white;border-color:ACCENT;background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #141818,stop:1 #143421);font-weight:600;}
    QWidget#page,QWidget#page QLabel,QWidget#page QCheckBox {background:transparent;}
    QListWidget,QTreeWidget,QScrollArea,QGraphicsView {border:0;}
    QListWidget::item,QTreeWidget::item {padding:5px;border:1px solid transparent;border-bottom-color:#2a2d31;}
    QListWidget::item:selected,QTreeWidget::item:selected {background:#1c4e32;color:white;border:1px solid ACCENT;border-radius:6px;}
    QListWidget,QTreeWidget {selection-color:#ffffff;selection-background-color:#1c4e32;}
    QHeaderView::section {background:#16181c;color:#bcbcc5;padding:8px;border:0;}
    QSplitter::handle {background:#101214;}
    QToolTip {background:#24242a;color:white;}
    QWidget:disabled {color:#87878e;}
    QScrollBar:vertical {background:#141619;width:10px;}
    QScrollBar::handle:vertical {background:#3c4044;min-height:25px;border-radius:4px;}
    QSlider::groove:horizontal {height:5px;background:#34383a;border-radius:2px;}
    QSlider::sub-page:horizontal {background:ACCENT;}
    QSlider::handle:horizontal {width:12px;margin:-5px 0;background:#20262a;border:2px solid white;border-radius:7px;}
    """.replace("ACCENT", accent)
