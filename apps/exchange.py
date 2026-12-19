"""Local PNG exchange between Studio, Patti Hub and Pattimage."""

import re
from datetime import datetime
from pathlib import Path
from uuid import uuid4

import shared
from PySide6.QtCore import QSize, Qt, QTimer, QUrl
from PySide6.QtGui import QDesktopServices, QIcon, QImageReader, QPixmap
from PySide6.QtWidgets import (
    QCheckBox,
    QDialog,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QListView,
    QListWidget,
    QListWidgetItem,
    QMessageBox,
    QVBoxLayout,
)


def folder(artwork=False):
    return (
        shared.LOCAL
        / "PattiCreative"
        / "Exchange"
        / ("Artwork" if artwork else "Frames")
    )


def send_artwork(document, title="Untitled"):
    if not document.layers:
        raise ValueError("Add a layer before sending artwork.")
    dest = folder(True)
    dest.mkdir(parents=True, exist_ok=True)
    title = re.sub(r"[^\w -]", "_", title[:48])
    name = f"Artwork-{title}-{datetime.now():%Y%m%d-%H%M%S}-{uuid4().hex[:10]}.png"
    path = dest / name
    document.export(path)
    return path


class SharedImages(QDialog):
    def __init__(self, parent, importing=False):
        super().__init__(parent)
        self.setWindowTitle("Shared Images")
        self.resize(780, 530)
        self.setMinimumSize(460, 330)
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.load_one)
        self.pending = []
        self.finished.connect(self.timer.stop)
        self.finished.connect(self.deleteLater)
        layout = QVBoxLayout(self)
        layout.setContentsMargins(18, 18, 18, 16)
        layout.setSpacing(12)
        head = QHBoxLayout()
        self.kind = shared.choices(["Studio Frames", "Pattimage Artwork"])
        head.addWidget(self.kind)
        self.search = QLineEdit()
        self.search.setPlaceholderText("Search by name or date…")
        self.search.setClearButtonEnabled(True)
        head.addWidget(self.search, 1)
        head.addWidget(shared.button("Refresh", self.refresh))
        layout.addLayout(head)
        self.grid = QListWidget()
        self.grid.setViewMode(QListView.IconMode)
        self.grid.setMovement(QListView.Static)
        self.grid.setResizeMode(QListView.Adjust)
        self.grid.setUniformItemSizes(True)
        self.grid.setIconSize(QSize(214, 120))
        self.grid.setGridSize(QSize(238, 193))
        self.grid.setStyleSheet(
            "QListWidget{background:#0e0e12;border:1px solid #303035;border-radius:8px;}"
            "QListWidget::item{padding:6px;border:1px solid transparent;}"
            "QListWidget::item:selected{background:#173325;border:1px solid #20c76a;border-radius:6px;}"
        )
        layout.addWidget(self.grid, 1)
        self.note = QLabel()
        self.note.setWordWrap(True)
        layout.addWidget(self.note)
        self.thumbnail = QCheckBox("Start a 1280 × 720 thumbnail with this image")
        self.thumbnail.setVisible(not importing)
        layout.addWidget(self.thumbnail)
        footer = QHBoxLayout()
        footer.addWidget(shared.button("Show folder", self.show_folder))
        footer.addStretch()
        footer.addWidget(shared.button("Cancel", self.reject))
        self.open_button = shared.button(
            "Add as layer" if importing else "Open in Pattimage", self.choose, "primary"
        )
        self.open_button.setDefault(True)
        footer.addWidget(self.open_button)
        layout.addLayout(footer)
        self.grid.itemActivated.connect(self.choose)
        self.grid.currentItemChanged.connect(self.update_button)
        self.search.textChanged.connect(self.refresh)
        self.kind.currentIndexChanged.connect(self.refresh)
        self.refresh()

    def directory(self):
        return folder(self.kind.currentIndex() == 1)

    def show_folder(self):
        path = self.directory()
        try:
            path.mkdir(parents=True, exist_ok=True)
            if not QDesktopServices.openUrl(QUrl.fromLocalFile(str(path))):
                raise OSError("Could not open " + str(path))
        except OSError as exc:
            QMessageBox.warning(self, "Shared Images", str(exc))

    def refresh(self):
        self.timer.stop()
        self.pending.clear()
        self.grid.clear()
        query = self.search.text().strip().casefold()
        candidates = []
        try:
            for path in self.directory().glob("*.png"):
                if path.is_symlink():
                    continue
                try:
                    stamp = path.stat().st_mtime
                    date = datetime.fromtimestamp(stamp).strftime("%d %b %Y %H:%M:%S")
                    if query in (path.name + " " + date).casefold():
                        candidates.append((stamp, path))
                except OSError:
                    continue
        except OSError as exc:
            self.note.setText(str(exc))
            self.update_button()
            return
        for stamp, path in sorted(candidates, reverse=True)[:60]:
            date = datetime.fromtimestamp(stamp).strftime("%d %b  ·  %H:%M:%S")
            match = re.fullmatch(
                r"(?:Frame|Artwork)-(.+)-\d{8}-\d{6}(?:-(\d+))?-[a-f0-9]{10}", path.stem
            )
            title = match[1] if match else path.stem
            if match and match[2]:
                date += "  ·  #" + match[2]
            item = QListWidgetItem(
                self.grid.fontMetrics().elidedText(title, Qt.ElideMiddle, 208)
                + "\n"
                + date
            )
            # Reserve the thumbnail area before the first asynchronous decode.
            item.setSizeHint(self.grid.gridSize())
            item.setData(Qt.UserRole, str(path))
            item.setToolTip(path.name)
            item.setFlags(item.flags() & ~Qt.ItemIsEnabled)
            self.grid.addItem(item)
            self.pending.append(item)
        if candidates:
            self.note.setText(
                f"Showing {len(self.pending)} of {len(candidates)} images, newest first."
            )
            self.timer.start(10)
        elif query:
            self.note.setText("No matching images.")
        elif self.kind.currentIndex():
            self.note.setText("In Pattimage, choose File → Send Artwork to Studio.")
        else:
            self.note.setText(
                "In Studio, choose File → Export → Send Timeline Frame to Pattimage."
            )
        self.update_button()

    def load_one(self):
        if not self.pending:
            self.timer.stop()
            return
        item = self.pending.pop(0)
        if not self.pending:
            self.timer.stop()
        reader = QImageReader(item.data(Qt.UserRole), b"png")
        size = reader.size()
        if (
            size.isValid()
            and not size.isEmpty()
            and max(size.width(), size.height()) <= 16384
            and size.width() * size.height() <= 32_000_000
        ):
            reader.setScaledSize(size.scaled(self.grid.iconSize(), Qt.KeepAspectRatio))
            image = reader.read()
            if not image.isNull():
                item.setIcon(QIcon(QPixmap.fromImage(image)))
                item.setText(item.text() + f"\n{size.width()} × {size.height()}")
                item.setFlags(item.flags() | Qt.ItemIsEnabled)
                if not self.path():
                    self.grid.setCurrentItem(item)
                self.update_button()
                return
        item.setText("Unavailable")

    def path(self):
        item = self.grid.currentItem()
        if item and item.flags() & Qt.ItemIsEnabled:
            return Path(item.data(Qt.UserRole))
        return None

    def update_button(self):
        self.open_button.setEnabled(self.path() is not None)

    def choose(self):
        path = self.path()
        if path and path.is_file():
            self.accept()
        else:
            self.refresh()
