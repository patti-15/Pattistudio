"""Pattimage workspace controls. Canvas overlays never enter the image buffers."""

import math

from PySide6.QtCore import QPointF, QRectF, QSignalBlocker, QSize, Qt, QTimer
from PySide6.QtGui import QColor, QIcon, QLinearGradient, QPainter, QPen, QPixmap
from PySide6.QtWidgets import (
    QCheckBox,
    QColorDialog,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QListWidget,
    QListWidgetItem,
    QMenu,
    QPushButton,
    QSizePolicy,
    QSlider,
    QSpinBox,
    QSplitter,
    QTabWidget,
    QToolBar,
    QVBoxLayout,
    QWidget,
)
from shared import action_button, button, choices, launch, logo, number

from .canvas import Layers
from .engine import MODES, STYLES, qt


class Ruler(QWidget):
    def __init__(self, canvas, vertical=False):
        super().__init__()
        self.canvas = canvas
        self.vertical = vertical
        if vertical:
            self.setFixedWidth(30)
        else:
            self.setFixedHeight(28)
        for bar in (canvas.verticalScrollBar(), canvas.horizontalScrollBar()):
            bar.valueChanged.connect(lambda: self.update())

    def paintEvent(self, e):
        with QPainter(self) as p:
            p.fillRect(self.rect(), QColor("#171a1e"))
            p.setPen(QColor("#bec3ca"))
            font = p.font()
            font.setPixelSize(11)
            p.setFont(font)
            t = self.canvas.viewportTransform()
            scale = t.m11()
            origin = t.dy() if self.vertical else t.dx()
            extent = self.height() if self.vertical else self.width()
            step = next(
                (
                    v
                    for v in [1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000]
                    if scale * v >= 52
                ),
                5000,
            )
            unit = step * scale / 10
            for n in range(
                math.floor(-origin / unit), math.ceil((extent - origin) / unit) + 1
            ):
                at = round(origin + n * unit)
                length = 9 if n % 10 == 0 else 6 if n % 5 == 0 else 3
                if self.vertical:
                    p.drawLine(30 - length, at, 30, at)
                else:
                    p.drawLine(at, 28 - length, at, 28)
                if not n % 10:
                    p.save()
                    if self.vertical:
                        p.translate(15, at)
                        p.rotate(-90)
                    else:
                        p.translate(at, 14)
                    p.drawText(-30, -13, 60, 17, Qt.AlignCenter, str(n * step // 10))
                    p.restore()


class Spectrum(QWidget):
    def __init__(self, editor):
        super().__init__()
        self.editor = editor
        self.setMinimumHeight(65)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        self.setCursor(Qt.CrossCursor)
        self.hue = 138
        self.drag = None

    def paintEvent(self, e):
        w, h = self.width() - 34, self.height() - 4
        with QPainter(self) as p:
            p.setRenderHint(QPainter.Antialiasing)
            p.setPen(Qt.NoPen)
            ramp = QLinearGradient(2, 0, w, 0)
            ramp.setColorAt(0, Qt.white)
            ramp.setColorAt(1, QColor.fromHsv(self.hue, 255, 255))
            rect = QRectF(2, 2, w, h)
            p.setBrush(ramp)
            p.drawRoundedRect(rect, 4, 4)
            dark = QLinearGradient(0, 2, 0, h + 2)
            dark.setColorAt(0, QColor(0, 0, 0, 0))
            dark.setColorAt(1, Qt.black)
            p.setBrush(dark)
            p.drawRoundedRect(rect, 4, 4)
            hues = QLinearGradient(0, 2, 0, h + 2)
            for i in range(7):
                hues.setColorAt(i / 6, QColor.fromHsv((360 - i * 60) % 360, 255, 255))
            p.setBrush(hues)
            p.drawRoundedRect(QRectF(w + 14, 2, 16, h), 4, 4)
            color = QColor(self.editor.ink.text())
            p.setBrush(Qt.NoBrush)
            p.setPen(QPen(Qt.white, 1.6))
            p.drawEllipse(
                QPointF(2 + w * color.hsvSaturationF(), 2 + h * (1 - color.valueF())),
                5,
                5,
            )
            p.drawRect(QRectF(w + 12, h * (1 - self.hue / 359), 20, 4))

    def mousePressEvent(self, event):
        self.drag = "hue" if event.position().x() > self.width() - 26 else "sv"
        self.mouseMoveEvent(event)

    def mouseReleaseEvent(self, event):
        self.drag = None

    def mouseMoveEvent(self, event):
        if not self.drag:
            return
        x = min(1, max(0, (event.position().x() - 2) / (self.width() - 34)))
        y = min(1, max(0, (event.position().y() - 2) / (self.height() - 4)))
        color = QColor(self.editor.ink.text())
        if self.drag == "hue":
            self.hue = round((1 - y) * 359)
            color.setHsv(self.hue, color.hsvSaturation(), color.value())
        else:
            color.setHsv(self.hue, round(x * 255), round((1 - y) * 255))
        self.editor.set_color(color.name())


def make_page(tabs, title, layout_type=QVBoxLayout):
    widget = QWidget()
    widget.setObjectName("page")
    tabs.addTab(widget, title)
    layout = layout_type(widget)
    layout.setContentsMargins(10, 8, 10, 8)
    layout.setSpacing(6)
    return layout


def color_panel(ed):
    tabs = QTabWidget()
    tabs.setMinimumHeight(120)
    tabs.setMaximumHeight(188)
    row = make_page(tabs, "Color", QHBoxLayout)
    col = QVBoxLayout()
    ed.ink = QPushButton()
    ed.ink.setFixedSize(34, 30)

    def choose():
        c = QColorDialog.getColor(QColor(ed.ink.text()), ed)
        if c.isValid():
            ed.set_color(c.name())

    ed.ink.clicked.connect(choose)
    ed.secondary = "#ffffff"

    def swap():
        old = ed.ink.text()
        ed.set_color(ed.secondary)
        ed.secondary = old

    col.addWidget(ed.ink)
    col.addWidget(
        action_button(
            "arrow-left-right", "Swap foreground and background", swap, size=15
        )
    )
    col.addStretch()
    row.addLayout(col)
    ed.spectrum = Spectrum(ed)
    row.addWidget(ed.spectrum, 1)
    ed.set_color("#14ed57")
    swatches = make_page(tabs, "Swatches", QGridLayout)
    for i, color in enumerate(
        [
            "#ffffff",
            "#babec6",
            "#63636f",
            "#202127",
            "#000000",
            "#f82348",
            "#ff9f1a",
            "#fef66d",
            "#17ef62",
            "#00c9b2",
            "#11a3ff",
            "#3454fc",
            "#9a50ff",
            "#ff70da",
            "#fbd6bc",
        ]
    ):
        swatch = button("", lambda c=color: ed.set_color(c))
        swatch.setToolTip(color)
        swatch.setStyleSheet(f"background:{color};border-radius:4px;min-height:12px;")
        swatches.addWidget(swatch, i // 5, i % 5)
    gradients = make_page(tabs, "Gradients", QGridLayout)
    for i, (a, b) in enumerate(
        [
            ("#00ff91", "#01585b"),
            ("#fa234d", "#8b20ce"),
            ("#fef678", "#ff7125"),
            ("#7b66ff", "#52d5fc"),
        ]
    ):

        def apply(start=a, end=b):
            if ed.doc.layer:
                ed.change(
                    effects={
                        **ed.doc.layer.effects,
                        "Gradient Overlay": dict(
                            STYLES["Gradient Overlay"], color=start, end=end
                        ),
                    },
                    enabled=True,
                )

        sample = button("", apply)
        sample.setToolTip("Apply gradient overlay to current layer")
        sample.setStyleSheet(
            f"background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 {a},stop:1 {b});min-height:18px;"
        )
        gradients.addWidget(sample, i // 2, i % 2)
    return tabs


def panel_stack(ed):
    side = QSplitter(Qt.Vertical)
    side.setMinimumWidth(318)
    side.setMaximumWidth(520)
    side.setChildrenCollapsible(False)
    side.setHandleWidth(9)
    side.addWidget(color_panel(ed))
    props = QTabWidget()
    side.addWidget(props)
    properties = make_page(props, "Properties")
    transform = QHBoxLayout()
    transform.addWidget(QLabel("Transform"), 1)
    ed.link = QCheckBox("Keep ratio")
    ed.link.setChecked(True)
    transform.addWidget(ed.link)
    properties.addLayout(transform)
    fields = QGridLayout()
    fields.setHorizontalSpacing(8)
    properties.addLayout(fields)
    ed.fields = {}
    for i, (key, title, low, high, unit) in enumerate(
        [
            ("x", "X", -32000, 32000, " px"),
            ("y", "Y", -32000, 32000, " px"),
            ("width", "W", 1, 16384, " px"),
            ("height", "H", 1, 16384, " px"),
            ("angle", "°", -360, 360, "°"),
            ("opacity", "Opacity", 0, 100, " %"),
            ("fill", "Fill", 0, 100, " %"),
            ("blur", "Blur", 0, 128, " px"),
        ]
    ):
        box = number(1, low, high)
        box.setButtonSymbols(QSpinBox.NoButtons)
        box.setSuffix(unit)
        box.setMinimumWidth(54)
        ed.fields[key] = box
        box.valueChanged.connect(lambda v, k=key: ed.edit_field(k, v))
        if i < 5:
            fields.addWidget(QLabel(title), i // 2, (i % 2) * 2)
            fields.addWidget(box, i // 2, (i % 2) * 2 + 1)
    row = QHBoxLayout()
    for art, tip, fn in [
        ("flip", "Flip horizontally", lambda: ed.toggle("flip_x")),
        ("vertical", "Flip vertically", lambda: ed.toggle("flip_y")),
        ("crosshair", "Center layer", ed.center),
    ]:
        row.addWidget(action_button(art, tip, fn, size=15))
    fields.addLayout(row, 2, 2, 1, 2)
    row = QHBoxLayout()
    row.addWidget(QLabel("Opacity"))
    ed.opacity_slider = QSlider(Qt.Horizontal)
    ed.opacity_slider.setRange(0, 100)

    def sliding(value):
        with QSignalBlocker(ed.fields["opacity"]):
            ed.fields["opacity"].setValue(value)
        if ed.opacity_slider.isSliderDown() and ed.doc.layer:
            original = ed.doc.layers
            try:
                ed.doc.update(opacity=value)
                ed.canvas.show_image(ed.doc.render())
            finally:
                ed.doc.layers = original
        else:
            ed.change(opacity=value)

    ed.opacity_slider.valueChanged.connect(sliding)
    ed.opacity_slider.sliderReleased.connect(
        lambda: ed.change(opacity=ed.opacity_slider.value())
    )
    row.addWidget(ed.opacity_slider, 1)
    ed.fields["opacity"].setFixedWidth(67)
    row.addWidget(ed.fields["opacity"])
    properties.addLayout(row)
    row = QHBoxLayout()
    row.addWidget(QLabel("Blend Mode"))
    ed.blend = choices(MODES)
    ed.blend.activated.connect(lambda: ed.change(blend=ed.blend.currentText()))
    row.addWidget(ed.blend, 1)
    properties.addLayout(row)
    properties.addStretch()
    adj = make_page(props, "Adjustments")
    ed.pixel = QCheckBox("Pixel perfect")
    ed.pixel.clicked.connect(lambda value: ed.change(pixel=value))
    adj.addWidget(ed.pixel)
    row = QHBoxLayout()
    row.addWidget(QLabel("Gaussian Blur"))
    row.addWidget(ed.fields["blur"])
    adj.addLayout(row)
    adj.addWidget(button("Brightness, Contrast && Saturation…", ed.adjust))
    adj.addWidget(button("Replace Image…", ed.replace_image))
    adj.addStretch()
    fx = make_page(props, "Effects")
    for name, fn in [
        ("Layer Style…", ed.styles),
        ("Inner Glow", lambda: ed.styles(glow="Inner Glow")),
        ("Outer Glow", lambda: ed.styles(glow="Outer Glow")),
        ("Instant Outline", ed.outline),
        ("Inner Cutout…", ed.cutout),
        ("Apply Style Preset…", ed.load_style),
        ("Enable / Disable Effects", lambda: ed.toggle("enabled")),
    ]:
        fx.addWidget(button(name, fn))
    fx.addStretch()
    layers = QTabWidget()
    side.addWidget(layers)
    layout = make_page(layers, "Layers")
    row = QHBoxLayout()
    ed.lock = action_button(
        "lock", "Lock or unlock layer", lambda: ed.toggle("locked"), size=15
    )
    ed.lock.setCheckable(True)
    row.addWidget(ed.lock)
    row.addWidget(QLabel("Fill"))
    row.addWidget(ed.fields["fill"])
    row.addStretch()
    row.addWidget(button("ƒx", ed.styles))
    row.addWidget(action_button("mask", "Mask from selection", ed.mask, size=16))
    layout.addLayout(row)
    ed.list = Layers()
    ed.list.setMinimumHeight(55)
    ed.list.setIconSize(QSize(44, 32))
    ed.list.setToolTip("Ctrl-click a layer to select its transparency")
    ed.list.currentRowChanged.connect(ed.pick)
    ed.list.itemChanged.connect(ed.visibility)
    ed.list.itemDoubleClicked.connect(
        lambda item: ed.text(ed.doc.layer) if ed.doc.layer.text else ed.styles()
    )
    ed.list.setContextMenuPolicy(Qt.CustomContextMenu)
    ed.list.customContextMenuRequested.connect(
        lambda point: ed.layer_menu.exec(ed.list.viewport().mapToGlobal(point))
    )
    layout.addWidget(ed.list, 1)
    row = QHBoxLayout()
    row.setSpacing(3)
    for art, tip, fn in [
        ("arrow-up", "Move layer up", lambda: ed.reorder(1)),
        ("arrow-down-to-line", "Move layer down", lambda: ed.reorder(-1)),
        ("copy", "Duplicate layer", ed.duplicate),
        ("folder-open", "Import layers", ed.import_images),
        ("plus", "New layer", ed.empty),
        ("trash", "Delete layer", ed.remove),
    ]:
        row.addWidget(action_button(art, tip, fn, size=17))
    layout.addLayout(row)
    channel_layout = make_page(layers, "Channels")
    ed.channels = QListWidget()
    ed.channels.setIconSize(QSize(76, 42))
    channel_layout.addWidget(ed.channels)

    def channel_views():
        if layers.currentIndex() != 1:
            return
        ed.channels.clear()
        image = ed.doc.render()
        image.thumbnail((76, 42))
        for key, name in zip("RGBA", ["Red", "Green", "Blue", "Alpha"]):
            item = QListWidgetItem(
                QIcon(QPixmap.fromImage(qt(image.getchannel(key)))), name
            )
            item.setData(Qt.UserRole, key)
            item.setToolTip("Double-click to load as a selection")
            ed.channels.addItem(item)

    ed.channels.itemDoubleClicked.connect(
        lambda item: ed.select(ed.doc.render().getchannel(item.data(Qt.UserRole)))
    )
    ed.show_channels = channel_views
    layers.currentChanged.connect(channel_views)
    history_layout = make_page(layers, "History")
    ed.history_list = QListWidget()
    ed.history_list.setToolTip("Click a step to go back to it; later steps stay until you edit")
    history_layout.addWidget(ed.history_list)

    def history_views():
        labels, current = ed.doc.steps()
        with QSignalBlocker(ed.history_list):
            ed.history_list.clear()
            for row, name in enumerate(labels):
                item = QListWidgetItem(name)
                if row > current:
                    item.setForeground(QColor("#6f7480"))
                ed.history_list.addItem(item)
            ed.history_list.setCurrentRow(current)
        ed.history_list.scrollToItem(ed.history_list.currentItem())

    ed.history_list.currentRowChanged.connect(
        lambda row: row >= 0 and QTimer.singleShot(0, lambda: ed.history_jump(row))
    )
    ed.show_history = history_views
    side.setSizes([165, 290, 330])
    return side


def mount(ed):
    menu = ed.menuBar()
    brand = QLabel(" Pattimage    │")
    brand.setStyleSheet("font-size:17px;font-weight:700;color:white;padding:0 14px 0 0")
    mark = QLabel()
    mark.setPixmap(logo().scaled(31, 31, Qt.KeepAspectRatio, Qt.SmoothTransformation))
    corner = QWidget(menu)
    ed.brand = corner
    corner.setStyleSheet("background:transparent")
    title = QHBoxLayout(corner)
    title.setContentsMargins(10, 0, 0, 0)
    title.addWidget(mark)
    title.addWidget(brand)
    corner.setFixedSize(corner.sizeHint())
    menu.setCornerWidget(corner, Qt.TopLeftCorner)
    corner.show()
    menu.setMinimumHeight(45)
    split = QSplitter()
    split.setChildrenCollapsible(False)
    ed.setCentralWidget(split)
    rail = QWidget()
    rail.setFixedWidth(78)
    bar = QVBoxLayout(rail)
    bar.setContentsMargins(9, 7, 9, 6)
    bar.setSpacing(2)
    bar.addWidget(
        action_button("home", "Open Patti Hub", lambda: launch(ed, "PattiHub"), size=22)
    )
    bar.addSpacing(5)
    strip = QWidget()
    strip.setObjectName("panel")
    buttons = QVBoxLayout(strip)
    buttons.setContentsMargins(4, 6, 4, 5)
    buttons.setSpacing(1)
    bar.addWidget(strip, 1)
    split.addWidget(rail)
    for tool, key, art in [
        ("Select", "A", "mouse-pointer-2"),
        ("Move", "V", "move"),
        ("Rectangle", "M", "box"),
        ("Lasso", "L", "lasso"),
        ("Wand", "W", "wand"),
        ("Crop", "C", "crop"),
        ("Picker", "I", "pipette"),
        ("Brush", "B", "brush"),
        ("Eraser", "E", "eraser"),
        ("Gradient", "G", "gradient"),
        ("Bucket", "Shift+G", "bucket"),
        ("Retouch", "O", "retouch"),
        ("Clone", "S", "clone"),
        ("Healing", "J", "heal"),
        ("Mask brush", "", "mask"),
        ("Text", "T", "type"),
        ("Shape", "U", "square"),
        ("Ellipse", "", "ellipse"),
        ("Polygon", "", "polygon"),
        ("Hand", "H", "hand"),
        ("Zoom", "Z", "search"),
    ]:
        tip = tool + (f"  ({key})" if key else "")
        b = action_button(art, tip, lambda t=tool: ed.tool(t), size=20)
        b.setObjectName("tool")
        b.setCheckable(True)
        b.setMinimumHeight(23)
        b.setMaximumHeight(42)
        b.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        if key:
            b.setShortcut(key)
        ed.tools[tool] = b
        buttons.addWidget(b)
    ed.chip = button("", lambda: ed.ink.click())
    ed.chip.setToolTip("Foreground color")
    ed.chip.setFixedSize(32, 28)
    buttons.addWidget(ed.chip, 0, Qt.AlignHCenter)
    center = QWidget()
    center.setObjectName("panel")
    body = QVBoxLayout(center)
    body.setContentsMargins(2, 3, 2, 2)
    body.setSpacing(3)
    split.addWidget(center)
    row = QHBoxLayout()
    ed.tab = QLabel()
    ed.tab.setStyleSheet(
        "background:#202926;border-top:2px solid #27c968;border-radius:5px;padding:6px 14px;font-weight:600;"
    )
    row.addWidget(ed.tab)
    row.addWidget(action_button("x", "Close document", ed.close_document, size=14))
    row.addWidget(action_button("plus", "New project", ed.new, size=16))
    row.addStretch()
    body.addLayout(row)
    tools = QHBoxLayout()
    tools.setContentsMargins(7, 4, 6, 5)
    tools.setSpacing(5)
    for art, name, fn in [
        ("image", "Import", ed.import_images),
        ("save", "Save", ed.save),
        ("upload", "Export", ed.export),
        ("undo-2", "Undo", ed.history),
        ("redo-2", "Redo", lambda: ed.history(True)),
    ]:
        b = action_button(
            art, name, fn, " " + name if name not in ("Undo", "Redo") else ""
        )
        if name == "Import":
            b.setObjectName("primary")
        if name == "Export":
            actions = QMenu(b)
            actions.addAction("Export image…", ed.export)
            actions.addAction("Quick PNG", lambda: ed.export(True))
            b.setMenu(actions)
        tools.addWidget(b)
    ed.zoom_label = button("100%", ed.canvas.actual)
    ed.zoom_label.setToolTip("Actual size")
    tools.addWidget(button("Fit", ed.canvas.fit))
    tools.addWidget(ed.zoom_label)
    for art, tip, fn in [
        ("minus", "Zoom out", lambda: ed.canvas.zoom(1 / 1.2)),
        ("plus", "Zoom in", lambda: ed.canvas.zoom(1.2)),
        ("grid-3x3", "Show grid", ed.canvas.toggle_grid),
        ("scan", "Thumbnail preview", ed.preview),
    ]:
        b = action_button(art, tip, fn, size=17)
        if art == "grid-3x3":
            b.setCheckable(True)
        tools.addWidget(b)
    tools.addStretch()
    body.addLayout(tools)
    ed.opts = QToolBar()
    ed.opts.setMovable(False)
    ed.opts.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Fixed)
    body.addWidget(ed.opts)
    view = QGridLayout()
    view.setSpacing(0)
    ed.rulers = (Ruler(ed.canvas), Ruler(ed.canvas, True))
    view.addWidget(ed.rulers[0], 0, 1)
    view.addWidget(ed.rulers[1], 1, 0)
    view.addWidget(ed.canvas, 1, 1)
    body.addLayout(view, 1)
    split.addWidget(panel_stack(ed))
    split.setStretchFactor(1, 1)
    split.setHandleWidth(7)
    split.setSizes([78, 1000, 355])
