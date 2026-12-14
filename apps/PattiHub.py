"""Patti Hub standalone launcher."""

import hashlib
import json
import re
import sys
import zipfile
from datetime import datetime
from pathlib import Path

import shared
from PySide6.QtCore import QSize, Qt, QUrl
from PySide6.QtGui import QDesktopServices, QIcon, QPixmap
from PySide6.QtWidgets import (
    QApplication,
    QFileDialog,
    QHBoxLayout,
    QHeaderView,
    QLabel,
    QLineEdit,
    QMainWindow,
    QMenu,
    QMessageBox,
    QTreeWidget,
    QTreeWidgetItem,
    QVBoxLayout,
    QWidget,
)
from shared import (
    GREEN,
    PRESETS,
    RED,
    button,
    choices,
    icon,
    launch,
    prefs,
    program,
    recent,
    remember,
    studio,
    theme,
)


class Hub(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Patti Hub")
        self.setWindowIcon(icon())
        self.resize(1080, 670)
        self.setMinimumSize(820, 480)
        central = QWidget()
        self.setCentralWidget(central)
        layout = QHBoxLayout(central)
        layout.setContentsMargins(0, 0, 0, 0)
        sidebar = QWidget()
        sidebar.setObjectName("rail")
        sidebar.setFixedWidth(236)
        layout.addWidget(sidebar)
        rail = QVBoxLayout(sidebar)
        rail.setContentsMargins(18, 26, 18, 24)
        rail.setSpacing(12)
        brand = QLabel("Patti Hub")
        brand.setObjectName("title")
        rail.addWidget(brand)
        rail.addSpacing(22)
        self.new = button("New Project", self.create, "primary")
        rail.addWidget(self.new)
        rail.addWidget(button("Open Project…", self.browse))
        rail.addWidget(button("Home", self.home))
        rail.addSpacing(22)
        rail.addWidget(QLabel("APPLICATIONS"))
        self.apps = []
        for video, title in [
            (True, "Patti’studio\nVideo Editing"),
            (False, "Pattimage\nImage Editing"),
        ]:
            b = button(title, lambda v=video: self.select(v))
            b.setCheckable(True)
            b.setIcon(icon(video))
            b.setIconSize(QSize(34, 34))
            b.setMinimumHeight(64)
            rail.addWidget(b)
            self.apps.append(b)
        rail.addStretch()
        rail.addWidget(button("Locate Patti’studio…", self.locate))
        main = QVBoxLayout()
        layout.addLayout(main, 1)
        main.setContentsMargins(30, 30, 30, 25)
        main.setSpacing(14)
        self.heading = QLabel()
        self.heading.setObjectName("title")
        self.status = QLabel()
        self.status.setObjectName("muted")
        main.addWidget(self.heading)
        main.addWidget(self.status)
        row = QHBoxLayout()
        self.presets = choices(PRESETS)
        row.addWidget(self.presets)
        self.start = button("Launch", self.create, "primary")
        row.addWidget(self.start)
        row.addStretch()
        main.addLayout(row)
        main.addSpacing(24)
        row = QHBoxLayout()
        row.addWidget(QLabel("Recent projects"))
        row.addStretch()
        self.search = QLineEdit()
        self.search.setPlaceholderText("Search name or folder")
        self.search.textChanged.connect(self.refresh)
        row.addWidget(self.search)
        self.sort = choices(["Last modified", "Name", "Size"])
        self.sort.currentIndexChanged.connect(self.refresh)
        row.addWidget(self.sort)
        main.addLayout(row)
        self.items = QTreeWidget()
        self.items.setHeaderLabels(["Project", "Details", "Modified", "Size"])
        self.items.setRootIsDecorated(False)
        self.items.header().setSectionResizeMode(0, QHeaderView.Stretch)
        self.items.setColumnWidth(1, 155)
        self.items.setColumnWidth(2, 145)
        self.items.setIconSize(QSize(80, 45))
        self.items.itemActivated.connect(
            lambda item, col: self.open_path(item.data(0, Qt.UserRole))
        )
        self.items.setContextMenuPolicy(Qt.CustomContextMenu)
        self.items.customContextMenuRequested.connect(self.menu)
        main.addWidget(self.items, 1)
        self.empty = QLabel("No recent projects match this view.")
        main.addWidget(self.empty)
        self.select(prefs().value("active", "video") == "video")

    def select(self, video):
        self.video = video
        prefs().setValue("active", "video" if video else "image")
        self.setStyleSheet(theme(RED if video else GREEN))
        self.apps[0].setChecked(video)
        self.apps[1].setChecked(not video)
        self.heading.setText("Patti’studio" if video else "Pattimage")
        self.start.setText(
            "Open video Home & presets" if video else "Create from preset"
        )
        self.presets.setVisible(not video)
        self.home()

    def home(self):
        self.search.clear()
        self.refresh()

    def showEvent(self, event):
        super().showEvent(event)
        self.refresh()

    def changeEvent(self, event):
        super().changeEvent(event)
        if (
            event.type() == event.Type.ActivationChange
            and self.isActiveWindow()
            and hasattr(self, "video")
        ):
            self.refresh()

    def refresh(self):
        if not hasattr(self, "items") or not hasattr(self, "video"):
            return
        exe, args = program("studio" if self.video else "Pattimage")
        ready = exe.is_file() and (not args or Path(args[0]).is_file())
        self.status.setText(
            ("Video editing   •   " if self.video else "Image editing   •   ")
            + ("Available locally" if ready else "Application not found")
        )
        self.items.clear()
        pinned = prefs().value("pinned", [], type=list)
        files = []
        for name in recent(self.video):
            if self.search.text().casefold() not in name.casefold():
                continue
            path = Path(name)
            try:
                stat = path.stat()
            except OSError:
                continue
            files.append(
                (
                    name not in pinned,
                    [-stat.st_mtime, path.name.lower(), -stat.st_size][
                        self.sort.currentIndex()
                    ],
                    name,
                    stat,
                )
            )
        for _, __, name, stat in sorted(files):
            path = Path(name)
            item = QTreeWidgetItem(
                [
                    ("★  " if name in pinned else "") + path.stem,
                    "",
                    datetime.fromtimestamp(stat.st_mtime).strftime("%d %b %Y %H:%M"),
                    f"{stat.st_size / 1048576:.2f} MB",
                ]
            )
            item.setToolTip(0, name)
            item.setData(0, Qt.UserRole, name)
            if self.video:
                try:
                    with path.open("rb") as handle:
                        profile = re.search(rb"<profile\s+[^>]+>", handle.read(8192))
                    if profile:
                        dims = dict(re.findall(rb'(width|height)="(\d+)"', profile[0]))
                        item.setText(1, f"{int(dims[b'width'])}×{int(dims[b'height'])}")
                    key = hashlib.md5(
                        path.absolute().as_posix().encode(), usedforsecurity=False
                    ).hexdigest()
                    thumb = (
                        shared.LOCAL
                        / "Pattistudio"
                        / "pattistudio"
                        / "project-thumbnails"
                        / (key + ".jpg")
                    )
                    if thumb.is_file():
                        item.setIcon(0, QIcon(str(thumb)))
                except (OSError, KeyError, ValueError):
                    pass
            else:
                try:
                    with zipfile.ZipFile(path) as archive:
                        if (
                            max(
                                archive.getinfo(k).file_size
                                for k in ("document.json", "preview.png")
                            )
                            > 2**20
                        ):
                            raise ValueError()
                        data = json.loads(archive.read("document.json"))
                        item.setText(
                            1,
                            "{}×{} · {} layers".format(
                                *data["size"], len(data["layers"])
                            ),
                        )
                        pix = QPixmap()
                        pix.loadFromData(archive.read("preview.png"), "PNG")
                        item.setIcon(0, QIcon(pix))
                except (
                    OSError,
                    ValueError,
                    TypeError,
                    LookupError,
                    RuntimeError,
                    zipfile.BadZipFile,
                ):
                    item.setText(1, "No preview")
            self.items.addTopLevelItem(item)
        self.empty.setVisible(not files)

    def locate(self):
        path, _ = QFileDialog.getOpenFileName(
            self,
            "Locate Patti’studio",
            str(studio().parent),
            "Patti’studio (pattistudio.exe)",
        )
        if path and Path(path).name.lower() == "pattistudio.exe":
            prefs().setValue("studio", path)
            self.refresh()

    def create(self):
        if self.video:
            launch(self, "studio")
        else:
            launch(self, "Pattimage", "--preset", self.presets.currentText())

    def browse(self):
        path, _ = QFileDialog.getOpenFileName(
            self,
            "Open Project",
            "",
            "Video (*.mlt)" if self.video else "Images (*.pattimage)",
        )
        if path:
            self.open_path(path)

    def open_path(self, path):
        if not Path(path).is_file():
            QMessageBox.warning(self, "Open", "Project no longer exists.")
        elif launch(self, "studio" if self.video else "Pattimage", path):
            remember(path, self.video)
            self.refresh()

    def menu(self, point):
        item = self.items.itemAt(point)
        if not item:
            return
        path = item.data(0, Qt.UserRole)
        pinned = prefs().value("pinned", [], type=list)
        menu = QMenu(self)
        menu.addAction("Open", lambda: self.open_path(path))
        menu.addAction(
            "Show folder",
            lambda: QDesktopServices.openUrl(
                QUrl.fromLocalFile(str(Path(path).parent))
            ),
        )
        pin = menu.addAction("Unpin" if path in pinned else "Pin")
        remove = menu.addAction("Remove from recent")
        choice = menu.exec(self.items.viewport().mapToGlobal(point))
        if choice == pin:
            prefs().setValue(
                "pinned",
                [p for p in pinned if p != path] if path in pinned else pinned + [path],
            )
        elif choice == remove:
            prefs().setValue("hidden", prefs().value("hidden", [], type=list) + [path])
        self.refresh()


if __name__ == "__main__":
    app = QApplication(sys.argv)
    if sys.argv[1:] == ["--self-test"]:
        import tempfile

        with tempfile.TemporaryDirectory() as folder:
            shared.LOCAL = Path(folder)
            window = Hub()
            window.select(False)
            app.processEvents()
            sys.exit(0 if "Available locally" in window.status.text() else 2)
    window = Hub()
    window.show()
    sys.exit(app.exec())
