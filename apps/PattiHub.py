"""Patti Hub standalone launcher."""

import hashlib
import re
import sys
import zipfile
from datetime import datetime
from pathlib import Path

import shared
import updates
from exchange import SharedImages
from pattimage.manifest import read_manifest
from PySide6.QtCore import QPointF, QRectF, QSize, Qt, QUrl
from PySide6.QtGui import (
    QBrush,
    QColor,
    QDesktopServices,
    QFont,
    QIcon,
    QLinearGradient,
    QPainter,
    QPainterPath,
    QPen,
    QPixmap,
    QRadialGradient,
)
from PySide6.QtWidgets import (
    QApplication,
    QDialog,
    QFileDialog,
    QGridLayout,
    QHBoxLayout,
    QHeaderView,
    QLabel,
    QLineEdit,
    QListView,
    QListWidget,
    QListWidgetItem,
    QMainWindow,
    QMenu,
    QMessageBox,
    QSizePolicy,
    QStackedWidget,
    QTreeWidget,
    QTreeWidgetItem,
    QVBoxLayout,
    QWidget,
)
from shared import (
    GREEN,
    PRESETS,
    RED,
    action_button,
    button,
    choices,
    glyph,
    icon,
    launch,
    logo,
    prefs,
    program,
    recent,
    remember,
    studio,
    theme,
)


class Banner(QWidget):
    def __init__(self):
        super().__init__()
        self.setMinimumHeight(130)
        self.setMaximumHeight(208)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)

    def paintEvent(self, event):
        with QPainter(self) as p:
            p.setRenderHint(QPainter.Antialiasing)
            p.setRenderHint(QPainter.SmoothPixmapTransform)
            w, h = self.width(), self.height()
            box = QRectF(1, 1, w - 2, h - 2)
            clip = QPainterPath()
            clip.addRoundedRect(box, 14, 14)
            p.setClipPath(clip)
            p.fillRect(box, QColor("#101115"))
            for x, y, color in [
                (0.53, 0.8, "#411270"),
                (0.64, 0.42, "#85203c"),
                (0.76, 0.35, "#006639"),
                (1, 0.7, "#5a101e"),
            ]:
                glow = QRadialGradient(x * w, y * h, h * 1.24)
                glow.setColorAt(0, QColor(color))
                glow.setColorAt(1, Qt.transparent)
                p.fillRect(box, glow)
            p.save()
            p.scale(w / 1300, h / 200)
            for i in range(32):
                path = QPainterPath(QPointF(392, 220))
                path.cubicTo(680, 206 - i * 3, 604, 16 + i, 830, 112 + i)
                path.cubicTo(1090, 220 - i * 3, 1170, 146 + i, 1350, 44 + i)
                line = QLinearGradient(405, 0, 1320, 0)
                for pos, c in [
                    (0, "#46107c"),
                    (0.27, "#a34cff"),
                    (0.45, "#ff1839"),
                    (0.7, "#05f399"),
                    (0.84, "#acff49"),
                    (1, "#ff083a"),
                ]:
                    color = QColor(c)
                    color.setAlpha(round((1 - i / 32) ** 2 * 145))
                    line.setColorAt(pos, color)
                p.setPen(QPen(line, 2))
                p.drawPath(path)
            p.restore()
            side = min(h * 0.74, w * 0.122)
            for name, x, angle in [("Studio", 0.63, -6), ("Pattimage", 0.775, 12)]:
                p.save()
                p.translate(w * x, h * 0.51)
                p.rotate(angle)
                logo_rect = QRectF(-side / 2, -side / 2, side, side)
                shape = QPainterPath()
                shape.addRoundedRect(logo_rect, side * 0.24, side * 0.24)
                edge = QColor("#ff2851" if name == "Studio" else "#12ee6b")
                p.setPen(Qt.NoPen)
                for thickness in range(32, 0, -2):
                    edge.setAlpha(9)
                    p.setPen(QPen(edge, thickness))
                    p.drawPath(shape)
                edge.setAlpha(240)
                p.setPen(QPen(edge, 2))
                p.setBrush(QColor("#630917" if name == "Studio" else "#004a25"))
                p.drawPath(shape.translated(0, 6))
                p.setClipPath(shape)
                pix = logo(name)
                p.drawPixmap(logo_rect, pix, QRectF(pix.rect()))
                p.restore()
            scale = min(w / 1240, h / 190)
            left = round(34 * scale)

            def title(size, weight, text, y, ink):
                font = QFont("Segoe UI")
                font.setPixelSize(max(10, round(size * scale)))
                font.setWeight(weight)
                p.setFont(font)
                p.setPen(QPen(QBrush(ink), 1))
                p.drawText(left, round(h * y), text)

            title(
                13,
                QFont.DemiBold,
                "P A T T I   C R E A T I V E   E C O S Y S T E M",
                0.205,
                QColor("#cccdd6"),
            )
            title(38, QFont.Bold, "Create · Edit · Design", 0.435, Qt.white)
            title(38, QFont.Bold, "In", 0.67, Qt.white)
            left += p.fontMetrics().horizontalAdvance("In ")
            rainbow = QLinearGradient(left, 0, left + 220 * scale, 0)
            for pos, c in [
                (0, "#f0068b"),
                (0.36, "#ff4442"),
                (0.67, "#ffae24"),
                (1, "#4cf734"),
            ]:
                rainbow.setColorAt(pos, QColor(c))
            title(38, QFont.Black, "One Place.", 0.67, rainbow)
            left = round(34 * scale)
            title(
                15,
                QFont.Normal,
                "Your personal creative hub for video and image production.",
                0.857,
                QColor("#c2c4ce"),
            )
            p.setPen(QPen(QColor("#36383e"), 1))
            p.setBrush(Qt.NoBrush)
            p.drawPath(clip)


def label(text, size=14, weight=400, color="#f5f5fa"):
    widget = QLabel(text)
    widget.setStyleSheet(
        f"color:{color};font-size:{size}px;font-weight:{weight};background:transparent;border:0;"
    )
    return widget


class Hub(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Patti Hub")
        self.preview_cache = {}
        self.setWindowIcon(QIcon(logo("PattiHub")))
        self.resize(1440, 850)
        self.setMinimumSize(900, 620)
        central = QWidget()
        self.setCentralWidget(central)
        layout = QHBoxLayout(central)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(0)
        self.sidebar = QWidget()
        self.sidebar.setObjectName("rail")
        self.sidebar.setFixedWidth(250)
        layout.addWidget(self.sidebar)
        rail = QVBoxLayout(self.sidebar)
        rail.setContentsMargins(16, 20, 16, 16)
        rail.setSpacing(10)
        brand = QHBoxLayout()
        mark = QLabel()
        mark.setPixmap(
            logo("PattiHub").scaled(54, 54, Qt.KeepAspectRatio, Qt.SmoothTransformation)
        )
        brand.addWidget(mark)
        text = QVBoxLayout()
        text.setSpacing(0)
        text.addWidget(label("Patti Hub", 22, 700))
        text.addWidget(label("Creative Workspace", 13, 400, "#babac4"))
        brand.addLayout(text, 1)
        rail.addLayout(brand)
        rail.addSpacing(14)
        self.new = action_button(
            "plus", "New Project", self.create, "  New Project", 21
        )
        self.new.setObjectName("newProject")
        rail.addWidget(self.new)
        rail.addWidget(
            action_button("folder-open", "Open Project", self.browse, "  Open Project…")
        )
        home = action_button("home", "Refresh projects", self.home, "  Home")
        home.setObjectName("home")
        rail.addWidget(home)
        rail.addSpacing(12)
        rail.addWidget(label("APPLICATIONS", 12, 600, "#afafb9"))
        self.apps = []
        self.main = QVBoxLayout()
        layout.addLayout(self.main, 1)
        self.main.setContentsMargins(20, 14, 20, 16)
        self.main.setSpacing(15)
        self.banner = Banner()
        self.main.addWidget(self.banner, 3)
        cards = QHBoxLayout()
        cards.setSpacing(16)
        self.descriptions = []
        self.badges = []
        for video, title, subtitle, art, tint, accent, description in [
            (
                True,
                "Patti’studio",
                "Video Editing",
                "Studio",
                "#4d101c",
                "#ff3752",
                "Edit videos, add effects, and animate your story.",
            ),
            (
                False,
                "Pattimage",
                "Image Editing",
                "Pattimage",
                "#07472a",
                "#1ded75",
                "Create thumbnails, graphics and layered images.",
            ),
        ]:
            b = button(
                title + "\n" + subtitle, lambda v=video: self.select(v), "product"
            )
            b.setCheckable(True)
            b.setIcon(QIcon(logo(art)))
            b.setIconSize(QSize(42, 42))
            b.setStyleSheet(
                f"QPushButton#product {{border-left:2px solid {accent};}} QPushButton#product:checked {{border:1px solid {accent};background:{tint};}}"
            )
            rail.addWidget(b)
            self.apps.append(b)
            card = QWidget()
            card.setObjectName("appcard")
            card.setStyleSheet(
                f"QWidget#appcard{{border-radius:14px;border:1px solid {tint};background:qlineargradient(x1:0,y1:0,x2:1,y2:0.65,stop:0 {tint},stop:.35 #121417,stop:.76 #121417,stop:1 {tint});}}"
            )
            line = QHBoxLayout(card)
            line.setContentsMargins(16, 12, 16, 12)
            line.setSpacing(14)
            badge = QLabel()
            badge.setPixmap(
                logo(art).scaled(74, 74, Qt.KeepAspectRatio, Qt.SmoothTransformation)
            )
            self.badges.append((badge, art))
            line.addWidget(badge)
            content = QVBoxLayout()
            content.setSpacing(2)
            content.addWidget(label(title, 21, 700))
            content.addWidget(label(subtitle, 15, 500, accent))
            detail = label(description, 12)
            detail.setMinimumWidth(0)
            detail.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
            self.descriptions.append(detail)
            content.addWidget(detail)
            line.addLayout(content, 1)
            go = action_button(
                "exit",
                "Open " + title,
                lambda v=video: launch(self, "studio" if v else "Pattimage"),
                " Open ",
            )
            go.setStyleSheet(
                f"QPushButton{{padding:10px 13px;background:#111216;border:1px solid {accent};border-radius:10px;font-weight:600;}} QPushButton:hover{{background:{tint};}}"
            )
            line.addWidget(go)
            cards.addWidget(card, 1)
        self.main.addLayout(cards)
        convert = button("PattiConvertor\nYouTube • MP3 / MP4", lambda: launch(self, "PattiConvertor"), "product")
        convert.setIcon(QIcon(logo("PattiConvertor")))
        convert.setIconSize(QSize(42, 42))
        convert.setStyleSheet("QPushButton#product {border-left:2px solid #ff821c;} QPushButton#product:hover {background:#43210f;}")
        rail.addWidget(convert)
        rail.addStretch()
        rail.addWidget(action_button("image", "Browse Studio frames and artwork", self.shared_images, "  Shared Images"))
        rail.addWidget(action_button("download", "Check for updates", self.show_updates, "  Updates"))
        rail.addWidget(
            action_button(
                "sliders-horizontal", "Hub settings", self.settings, "  Settings"
            )
        )
        quick = QWidget()
        quick.setObjectName("panel")
        links = QVBoxLayout(quick)
        links.addWidget(label("Quick Create", 15, 600))
        for name, art, fn in [
            ("Video Project", "film", lambda: launch(self, "studio")),
            (
                "Thumbnail (1280 × 720)",
                "image",
                lambda: self.preset("YouTube Thumbnail"),
            ),
            ("Custom Project…", "file-plus", lambda: self.preset("Custom")),
            ("Empatti Template…", "image", lambda: launch(self, "Pattimage", "--tool", "template")),
            ("Logo Animation…", "film", lambda: launch(self, "Pattimage", "--tool", "logo")),
            ("Cut Out a Character…", "film", lambda: launch(self, "Pattimage", "--tool", "cutout")),
        ]:
            links.addWidget(action_button(art, name, fn, "  " + name, 16))
        rail.addWidget(quick)
        self.heading = label("", 17, 600)
        self.status = label("", 12, 400, "#a9aeb7")
        head = QHBoxLayout()
        head.addWidget(self.heading)
        head.addStretch()
        head.addWidget(self.status)
        self.main.addLayout(head)
        self.preset_panel = QWidget()
        self.preset_grid = QGridLayout(self.preset_panel)
        self.preset_grid.setContentsMargins(0, 0, 0, 0)
        self.preset_grid.setSpacing(8)
        self.preset_buttons = []
        for key, title, art, c in [
            ("YouTube Thumbnail", "Thumbnail", "video", "#ff3443"),
            ("Full HD Thumbnail", "Full HD", "monitor", "#a66cff"),
            ("4K Artwork", "4K Artwork", "image", "#39baff"),
            ("YouTube Banner", "Banner", "image", "#11d4bb"),
            ("Profile Image", "Profile", "user", "#f6ae31"),
            ("Vertical Story", "Story", "phone", "#875bff"),
            ("Square Post", "Square", "square", "#e684fb"),
            ("Custom", "Custom…", "plus", "#d8dce2"),
        ]:
            if key in PRESETS:
                width, height = PRESETS[key]
                title += f"\n{width} × {height}"
            b = button(title, lambda k=key: self.preset(k), "preset")
            b.setIcon(glyph(art, c))
            b.setIconSize(QSize(22, 22))
            b.setToolTip(key)
            b.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Fixed)
            self.preset_buttons.append(b)
        self.main.addWidget(self.preset_panel)
        self.start = action_button(
            "film", "Open Studio presets", self.create, "   Open video Home & presets"
        )
        self.main.addWidget(self.start)
        row = QHBoxLayout()
        recent_icon = QLabel()
        recent_icon.setPixmap(glyph("clock").pixmap(21, 21))
        row.addWidget(recent_icon)
        row.addWidget(label("Recent Projects", 18, 600))
        row.addStretch()
        self.search = QLineEdit()
        self.search.setPlaceholderText("Search projects or folders…")
        self.search.addAction(glyph("search"), QLineEdit.LeadingPosition)
        self.search.setClearButtonEnabled(True)
        self.search.setMinimumWidth(188)
        self.search.setMaximumWidth(320)
        self.search.textChanged.connect(self.refresh)
        row.addWidget(self.search, 1)
        self.sort = choices(["Last modified", "Name", "Size"])
        self.sort.currentIndexChanged.connect(self.refresh)
        row.addWidget(self.sort)
        self.views = []
        for i, art in enumerate(("list", "layout-grid")):
            b = action_button(art, ("List", "Grid")[i], lambda n=i: self.switch_view(n))
            b.setCheckable(True)
            self.views.append(b)
            row.addWidget(b)
        self.main.addLayout(row)
        self.stack = QStackedWidget()
        self.items = QTreeWidget()
        self.items.setHeaderLabels(["Project", "Details", "Modified", "Size", ""])
        self.items.setRootIsDecorated(False)
        self.items.header().setSectionResizeMode(0, QHeaderView.Stretch)
        self.items.header().setStretchLastSection(False)
        for index, width in enumerate([0, 165, 147, 95, 42]):
            if index:
                self.items.setColumnWidth(index, width)
        self.items.setIconSize(QSize(84, 46))
        self.tiles = QListWidget()
        self.tiles.setViewMode(QListView.IconMode)
        self.tiles.setMovement(QListView.Static)
        self.tiles.setResizeMode(QListView.Adjust)
        self.tiles.setGridSize(QSize(214, 150))
        self.tiles.setIconSize(QSize(186, 105))
        for view in (self.items, self.tiles):
            self.stack.addWidget(view)
            view.setContextMenuPolicy(Qt.CustomContextMenu)
            view.customContextMenuRequested.connect(self.menu)
        self.items.itemActivated.connect(
            lambda item, col: (
                self.open_path(item.data(0, Qt.UserRole)) if col != 4 else None
            )
        )
        self.items.itemClicked.connect(
            lambda item, col: (
                self.menu(self.items.visualItemRect(item).center())
                if col == 4
                else None
            )
        )
        self.tiles.itemActivated.connect(
            lambda item: self.open_path(item.data(Qt.UserRole))
        )
        self.empty = label("No recent projects in this view.", 14, 400, "#a8aab4")
        self.empty.setAlignment(Qt.AlignCenter)
        self.stack.addWidget(self.empty)
        self.main.addWidget(self.stack, 5)
        self.view_index = int(prefs().value("view", 0)) % 2
        self.select(prefs().value("active", "image") == "video")
        self.arrange()

    def arrange(self):
        compact = self.width() < 1180
        self.sidebar.setFixedWidth(214 if compact else 252)
        self.main.setSpacing(10 if self.height() < 750 else 16)
        self.banner.setMaximumHeight(max(130, min(204, self.height() // 4 - 15)))
        cols = 4 if self.width() < 1390 else 8
        for i, b in enumerate(self.preset_buttons):
            self.preset_grid.addWidget(b, i // cols, i % cols)
        for d in self.descriptions:
            d.setVisible(self.width() > 1260)
        for badge, art in self.badges:
            size = 46 if compact else 74
            badge.setPixmap(
                logo(art).scaled(
                    size, size, Qt.KeepAspectRatio, Qt.SmoothTransformation
                )
            )
        self.items.setColumnHidden(2, compact)
        self.items.setColumnHidden(3, self.width() < 1020)

    def resizeEvent(self, e):
        super().resizeEvent(e)
        if hasattr(self, "preset_buttons"):
            self.arrange()

    def switch_view(self, index):
        self.view_index = index
        prefs().setValue("view", index)
        for i, b in enumerate(self.views):
            b.setChecked(i == index)
        self.stack.setCurrentIndex(index if self.items.topLevelItemCount() else 2)

    def preset(self, key):
        launch(self, "Pattimage", "--preset", key)

    def select(self, video):
        self.video = video
        prefs().setValue("active", "video" if video else "image")
        self.setStyleSheet(
            theme(RED if video else GREEN)
            + """
        QMainWindow,QWidget#centralwidget {background:#0d0e12;}
        QWidget#rail QPushButton {text-align:left;border-radius:9px;padding:9px 11px;min-height:21px;border-color:#1d1f24;}
        QWidget#rail QPushButton#newProject {background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #f73543,stop:.5 #b0158b,stop:1 #5628db);font-size:15px;font-weight:700;}
        QWidget#rail QPushButton#home {border-left:3px solid #db24e8;}
        QWidget#rail QWidget#panel QPushButton {padding:3px 0;background:transparent;border:0;font-size:12px;}
        QWidget#rail QWidget#panel QPushButton:hover {color:#95f6ce;}
        QPushButton#preset {padding:6px 2px;border-radius:10px;min-height:43px;font-size:12px;}
        QTreeWidget,QListWidget {background:#16171b;border:1px solid #2b2d32;border-radius:10px;}
        QTreeWidget::item {padding:9px;}
        """
        )
        self.apps[0].setChecked(video)
        self.apps[1].setChecked(not video)
        self.heading.setText(
            "Create New Video Project" if video else "Create New Image Project"
        )
        self.start.setVisible(video)
        self.preset_panel.setVisible(not video)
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

    def project_preview(self, path, stat):
        # Reuse both the thumbnail and manifest while typing in Search.
        stamp = (stat.st_ino, stat.st_size, stat.st_mtime_ns)
        cached = self.preview_cache.get(path)
        if cached and cached[0] == stamp:
            return cached[1], cached[2]
        with zipfile.ZipFile(path) as archive:
            if archive.getinfo("preview.png").file_size > 1024**2:
                raise ValueError("Oversized preview")
            data = read_manifest(archive)
            width, height = data["size"]
            count = len(data["layers"])
            details = f"{width}×{height} · {count} {'layer' if count == 1 else 'layers'}"
            image = archive.read("preview.png")
        # Project previews are generated at up to 320 by 180 pixels.
        if (
            image[:8] != b"\x89PNG\r\n\x1a\n"
            or image[12:16] != b"IHDR"
            or not 0 < int.from_bytes(image[16:20], "big") <= 320
            or not 0 < int.from_bytes(image[20:24], "big") <= 180
        ):
            raise ValueError("Invalid preview size")
        pix = QPixmap()
        if not pix.loadFromData(image, "PNG"):
            raise ValueError("Invalid preview")
        preview = QIcon(pix)
        if len(self.preview_cache) >= 100 and path not in self.preview_cache:
            self.preview_cache.pop(next(iter(self.preview_cache)))
        self.preview_cache[path] = (stamp, details, preview)
        return details, preview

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
        self.tiles.clear()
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
                    details, preview = self.project_preview(path, stat)
                    item.setText(1, details)
                    item.setIcon(0, preview)
                except (
                    OSError,
                    ValueError,
                    TypeError,
                    LookupError,
                    RuntimeError,
                    zipfile.BadZipFile,
                ):
                    item.setText(1, "No preview")
            if item.icon(0).isNull():
                item.setIcon(0, icon(self.video))
            tile = QListWidgetItem(item.icon(0), item.text(0))
            tile.setData(Qt.UserRole, name)
            tile.setToolTip(name)
            self.tiles.addItem(tile)
            item.setText(4, "•••")
            item.setText(
                0,
                item.text(0)
                + "\n"
                + self.items.fontMetrics().elidedText(
                    name, Qt.ElideMiddle, max(100, self.items.columnWidth(0) - 130)
                ),
            )
            self.items.addTopLevelItem(item)
        self.switch_view(self.view_index)

    def shared_images(self):
        dialog = SharedImages(self)
        if dialog.exec() and dialog.path():
            args = ["--thumbnail-from"] if dialog.thumbnail.isChecked() else []
            launch(self, "Pattimage", *args, str(dialog.path()))

    def show_updates(self):
        self.updater.check(manual=True)

    def settings(self):
        dialog = QDialog(self)
        dialog.setWindowTitle("Patti Hub settings")
        layout = QVBoxLayout(dialog)
        layout.addWidget(QLabel("Patti’studio location"))
        path = QLineEdit(str(studio()))
        path.setReadOnly(True)
        path.setMinimumWidth(420)
        layout.addWidget(path)

        def locate():
            self.locate()
            path.setText(str(studio()))

        layout.addWidget(button("Locate Patti’studio…", locate))
        layout.addWidget(QLabel("Recent projects"))
        restore = button(
            "Restore hidden projects", lambda: prefs().setValue("hidden", [])
        )
        restore.clicked.connect(lambda: restore.setEnabled(False))
        layout.addWidget(restore)
        layout.addWidget(button("Done", dialog.accept))
        dialog.exec()
        self.refresh()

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
            launch(self, "Pattimage", "--preset", "YouTube Thumbnail")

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
        view = self.stack.currentWidget()
        item = view.itemAt(point)
        if not item:
            return
        path = (
            item.data(0, Qt.UserRole) if view is self.items else item.data(Qt.UserRole)
        )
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
        choice = menu.exec(view.viewport().mapToGlobal(point))
        if choice == pin:
            prefs().setValue(
                "pinned",
                [p for p in pinned if p != path] if path in pinned else pinned + [path],
            )
        elif choice == remove:
            prefs().setValue("hidden", prefs().value("hidden", [], type=list) + [path])
        self.refresh()


if __name__ == "__main__":
    shared.desktop_identity("PattiHub")
    app = QApplication(sys.argv)
    if sys.argv[1:] == ["--self-test"]:
        import tempfile

        with tempfile.TemporaryDirectory() as folder:
            shared.LOCAL = Path(folder)
            window = Hub()
            window.select(False)
            app.processEvents()
            sys.exit(0 if "Available locally" in window.status.text() else 2)
    sys.exit(updates.run_hub(app, Hub, "--check-updates" in sys.argv))
