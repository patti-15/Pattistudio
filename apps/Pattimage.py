"""Pattimage, offline thumbnail editor."""

import json
import sys
import uuid
import zipfile
from dataclasses import replace
from pathlib import Path

from pattimage.canvas import Canvas, Layers
from pattimage.dialogs import Form, New, Styles, Text
from pattimage.engine import (
    MODES,
    STYLES,
    Document,
    Layer,
    check_size,
    modify,
    pil,
    qt,
    read_image,
    rgba,
    validate,
)
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps
from PySide6.QtCore import QSignalBlocker, QSize, Qt, QTimer
from PySide6.QtGui import QIcon, QPixmap
from PySide6.QtWidgets import (
    QApplication,
    QCheckBox,
    QFileDialog,
    QFormLayout,
    QHBoxLayout,
    QInputDialog,
    QLabel,
    QListWidgetItem,
    QMainWindow,
    QMessageBox,
    QSplitter,
    QVBoxLayout,
    QWidget,
)
from shared import (
    LOCAL,
    button,
    choices,
    color_button,
    icon,
    launch,
    number,
    prefs,
    remember,
    theme,
)

EDIT_ERRORS = (
    OSError,
    ValueError,
    TypeError,
    LookupError,
    OverflowError,
    RuntimeError,
    zipfile.BadZipFile,
    Image.DecompressionBombError,
    SyntaxError,
    AttributeError,
)


class Editor(QMainWindow):
    def __init__(self):
        super().__init__()
        self.doc = Document((1280, 720))
        self.doc.saved = (self.doc.size, ())
        self.path = None
        self.suggested = Path.home() / "Pictures" / "Untitled.pattimage"
        self.recovery = (
            LOCAL / "PattiCreative" / "Recovery" / (uuid.uuid4().hex + ".pattimage")
        )
        self.clipstyle = None
        self.sources = set()
        self.thumbnails = {}
        self.setStyleSheet(theme())
        self.setWindowIcon(icon())
        self.setAcceptDrops(True)
        self.resize(1320, 830)
        self.canvas = Canvas(self)
        self.tools = {}
        self.make_menus()
        opts = self.addToolBar("Tool options")
        opts.setMovable(False)
        self.mode = choices(["New", "Add", "Subtract", "Intersect"])
        self.tolerance = number(28, 0, 255)
        self.tolerance.setPrefix("Tolerance  ")
        self.contiguous = QCheckBox("Contiguous")
        self.contiguous.setChecked(True)
        self.brush = number(30, 1, 800)
        self.brush.setPrefix("Size  ")
        self.soft = number(100)
        self.soft.setPrefix("Hardness  ")
        self.strength = number(100)
        self.strength.setPrefix("Opacity  ")
        self.shapes = choices(["Rectangle", "Ellipse", "Rounded", "Triangle", "Arrow"])
        self.ink = color_button("#22cf76")
        self.options = {}
        for widget, tools in [
            (self.mode, "Rectangle Ellipse Lasso Polygon Wand"),
            (self.tolerance, "Wand"),
            (self.contiguous, "Wand"),
            (self.shapes, "Shape"),
            (self.brush, "Brush Eraser Mask brush"),
            (self.soft, "Brush Eraser Mask brush"),
            (self.strength, "Brush Eraser Mask brush"),
        ]:
            self.options[opts.addWidget(widget)] = tools
        opts.addWidget(self.ink)
        opts.addSeparator()
        for label, fn in [
            ("Import", self.import_images),
            ("Fit", self.canvas.fit),
            ("Save", self.save),
            ("Export…", self.export),
            ("Quick PNG", lambda: self.export(True)),
        ]:
            opts.addWidget(button(label, fn, "primary" if label == "Export…" else ""))
        split = QSplitter()
        self.setCentralWidget(split)
        left = QWidget()
        bar = QVBoxLayout(left)
        bar.setSpacing(3)
        left.setFixedWidth(148)
        split.addWidget(left)
        for tool, key in [
            ("Move", "V"),
            ("Rectangle", "M"),
            ("Ellipse", ""),
            ("Lasso", "L"),
            ("Polygon", ""),
            ("Wand", "W"),
            ("Crop", "C"),
            ("Brush", "B"),
            ("Eraser", "E"),
            ("Mask brush", ""),
            ("Text", "T"),
            ("Shape", "U"),
            ("Picker", "I"),
            ("Hand", "H"),
            ("Zoom", "Z"),
        ]:
            b = button(tool + ("   " + key if key else ""), lambda t=tool: self.tool(t))
            symbols = {
                "Move": "✥",
                "Rectangle": "▭",
                "Ellipse": "◯",
                "Lasso": "∿",
                "Polygon": "⬡",
                "Wand": "✧",
                "Crop": "⌗",
                "Brush": "✎",
                "Eraser": "▱",
                "Mask brush": "◩",
                "Text": "T",
                "Shape": "△",
                "Picker": "⊙",
                "Hand": "✋",
                "Zoom": "⊕",
            }
            b.setText(symbols[tool] + "   " + tool + ("   " + key if key else ""))
            b.setStyleSheet("text-align:left")
            b.setCheckable(True)
            if key:
                b.setShortcut(key)
            self.tools[tool] = b
            bar.addWidget(b)
        bar.addStretch()
        split.addWidget(self.canvas)
        side = QWidget()
        side.setMinimumWidth(270)
        layout = QVBoxLayout(side)
        layout.addWidget(QLabel("PROPERTIES"))
        form = QFormLayout()
        self.fields = {}
        for a, b in [
            ("x", "y"),
            ("width", "height"),
            ("angle", "opacity"),
            ("fill", "blur"),
        ]:
            row = QHBoxLayout()
            for key in (a, b):
                low, high = {
                    "x": (-32000, 32000),
                    "y": (-32000, 32000),
                    "width": (1, 16384),
                    "height": (1, 16384),
                    "angle": (-360, 360),
                    "blur": (0, 128),
                }.get(key, (0, 100))
                box = number(1, low, high)
                box.setPrefix(
                    {
                        "width": "W",
                        "height": "H",
                        "angle": "°",
                        "opacity": "Opacity",
                    }.get(key, key.title())
                    + "  "
                )
                self.fields[key] = box
                box.valueChanged.connect(lambda v, k=key: self.edit_field(k, v))
                row.addWidget(box)
            form.addRow(row)
        self.link = QCheckBox("Keep ratio")
        self.link.setChecked(True)
        self.pixel = QCheckBox("Pixel perfect")
        self.pixel.clicked.connect(lambda value: self.change(pixel=value))
        form.addRow(self.link, self.pixel)
        self.blend = choices(MODES)
        self.blend.activated.connect(
            lambda: self.change(blend=self.blend.currentText())
        )
        form.addRow("Blend", self.blend)
        layout.addLayout(form)
        layout.addWidget(button("ƒx    Layer Style…", self.styles, "primary"))
        layout.addSpacing(10)
        layout.addWidget(QLabel("LAYERS     ·     Ctrl-click to select alpha"))
        self.list = Layers()
        self.list.setIconSize(QSize(52, 40))
        self.list.currentRowChanged.connect(self.pick)
        self.list.itemChanged.connect(self.visibility)
        self.list.itemDoubleClicked.connect(
            lambda item: (
                self.text(self.doc.layer) if self.doc.layer.text else self.styles()
            )
        )
        self.list.setContextMenuPolicy(Qt.CustomContextMenu)
        self.list.customContextMenuRequested.connect(
            lambda point: self.layer_menu.exec(self.list.viewport().mapToGlobal(point))
        )
        layout.addWidget(self.list, 1)
        row = QHBoxLayout()
        for label, fn in [
            ("+", self.empty),
            ("↑", lambda: self.reorder(1)),
            ("↓", lambda: self.reorder(-1)),
            ("Copy", self.duplicate),
            ("Mask", self.mask),
            ("−", self.remove),
        ]:
            row.addWidget(button(label, fn))
        layout.addLayout(row)
        split.addWidget(side)
        split.setStretchFactor(1, 1)
        split.setSizes([114, 880, 315])
        self.tool("Move")
        self.refresh()
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.autosave)
        self.timer.start(120000)

    def make_menus(self):
        def menu(label, items):
            group = self.menuBar().addMenu(label)
            for name, key, fn in items:
                act = group.addAction(name)
                if key:
                    act.setShortcut(key)
                act.triggered.connect(lambda checked=False, f=fn: f())
            return group

        menu(
            "File",
            [
                ("New…", "Ctrl+N", self.new),
                ("Open…", "Ctrl+O", self.open),
                ("Import layers…", "Ctrl+Alt+I", self.import_images),
                ("Save", "Ctrl+S", self.save),
                ("Save As…", "Ctrl+Shift+S", lambda: self.save(True)),
                ("Save as Template…", "", lambda: self.template(True)),
                ("New from Template…", "", self.template),
                ("Recover autosave…", "", self.recover),
                ("Export…", "Ctrl+Shift+E", self.export),
                ("Quick export PNG", "Ctrl+Alt+E", lambda: self.export(True)),
                ("Open Patti Hub", "", lambda: launch(self, "PattiHub")),
                ("Close", "Ctrl+W", self.close),
            ],
        )
        menu(
            "Edit",
            [
                ("Undo", "Ctrl+Z", self.history),
                ("Redo", "Ctrl+Shift+Z", lambda: self.history(True)),
                ("Copy", "Ctrl+C", self.copy),
                ("Cut", "Ctrl+X", lambda: self.copy(True)),
                ("Paste", "Ctrl+V", self.paste),
                ("Delete selected pixels", "Delete", self.delete),
                (
                    "Fill selection",
                    "G",
                    lambda: self.paint(self.doc.selection, "Brush"),
                ),
                ("Free Transform", "Ctrl+T", lambda: self.tool("Move")),
            ],
        )
        menu(
            "Image",
            [
                ("Crop to selection", "", self.crop),
                ("Flip horizontal", "", lambda: self.toggle("flip_x")),
                ("Flip vertical", "", lambda: self.toggle("flip_y")),
                ("Center layer", "", self.center),
                ("Adjust colors…", "", self.adjust),
            ],
        )
        self.layer_menu = menu(
            "Layer",
            [
                ("New layer", "Ctrl+Shift+N", self.empty),
                ("New text…", "", self.text),
                ("Edit text…", "", lambda: self.text(self.doc.layer)),
                ("Duplicate", "", self.duplicate),
                ("Layer via Copy", "Ctrl+J", self.via),
                ("Layer via Cut", "Ctrl+Shift+J", lambda: self.via(True)),
                ("Rename…", "", self.rename),
                ("Lock / unlock", "", lambda: self.toggle("locked")),
                ("Replace image…", "", self.replace_image),
                ("Delete layer", "", self.remove),
                ("Layer Style…", "", self.styles),
                ("Copy style", "", self.copy_style),
                ("Paste style", "", self.paste_style),
                ("Clear style", "", lambda: self.change(effects={})),
                ("Enable / disable effects", "", lambda: self.toggle("enabled")),
                ("Save style preset…", "", self.save_style),
                ("Load style preset…", "", self.load_style),
                (
                    "Gaming Glow",
                    "",
                    lambda: self.change(
                        effects={
                            k: STYLES[k]
                            for k in ("Outer Glow", "Stroke", "Drop Shadow")
                        },
                        enabled=True,
                    ),
                ),
                ("Instant Outline", "", lambda: self.outline()),
                ("Inner Cutout…", "", self.cutout),
                ("Mask from selection", "", self.mask),
                ("Toggle mask", "", lambda: self.toggle("masked")),
                ("Invert mask", "", self.invert_mask),
                ("Apply mask", "", self.apply_mask),
                ("Remove mask", "", lambda: self.change(mask=None)),
            ],
        )
        sel = menu(
            "Select",
            [
                (
                    "All",
                    "Ctrl+A",
                    lambda: self.select(Image.new("L", self.doc.size, 255)),
                ),
                ("Deselect", "Ctrl+D", lambda: self.select(None)),
                ("Inverse", "Ctrl+Shift+I", self.inverse),
                ("Layer transparency", "", lambda: self.alpha(self.doc.index)),
            ],
        )
        sub = sel.addMenu("Modify")
        for kind in ["Expand", "Contract", "Feather", "Border", "Smooth"]:
            sub.addAction(kind + "…", lambda checked=False, k=kind: self.modify(k))
        menu(
            "Filter",
            [
                (k, "", lambda t=k: self.filter(t))
                for k in ["Sharpen", "Grayscale", "Invert", "Pixelate", "Noise"]
            ],
        )
        menu(
            "View",
            [
                ("Fit", "Ctrl+0", self.canvas.fit),
                ("Actual size", "Ctrl+1", self.canvas.resetTransform),
                ("Zoom in", "Ctrl++", lambda: self.canvas.zoom(1.2)),
                ("Zoom out", "Ctrl+-", lambda: self.canvas.zoom(1 / 1.2)),
                ("Thumbnail preview", "", self.preview),
            ],
        )
        menu(
            "Help",
            [
                (
                    "Workflow",
                    "",
                    lambda: QMessageBox.information(
                        self,
                        "Pattimage",
                        "Import images, then drag to move or drag the lower-right handle to resize.\n"
                        "Ctrl-click a layer to select transparency. Use Select → Modify → Contract, then Delete.\n"
                        "Double-click text to edit it. Use Layer Style to edit effects. Double-click ends a polygon.",
                    ),
                )
            ],
        )

    def tool(self, name):
        self.canvas.tool = name
        self.canvas.points = []
        for key, b in self.tools.items():
            b.setChecked(key == name)
        for act, names in self.options.items():
            act.setVisible(name in names)
        self.canvas.setFocus()
        self.canvas.viewport().update()
        self.status()

    def status(self):
        w, h = self.doc.size
        self.statusBar().showMessage(
            f"   {w} × {h}     RGB / 8     {self.canvas.transform().m11() * 100:.0f}%"
            f"      {self.canvas.tool}     {len(self.doc.layers)} layers"
        )
        dirty = self.doc.saved != (self.doc.size, self.doc.layers)
        self.setWindowTitle(
            ("* " if dirty else "")
            + (self.path or self.suggested).name
            + "   —   Pattimage"
        )

    def refresh(self):
        thumbs = {}
        with QSignalBlocker(self.list):
            self.list.clear()
            for layer in reversed(self.doc.layers):
                if layer not in self.thumbnails:
                    preview = layer.source().copy()
                    preview.thumbnail((52, 40))
                    self.thumbnails[layer] = QIcon(QPixmap.fromImage(qt(preview)))
                thumbs[layer] = self.thumbnails[layer]
                item = QListWidgetItem(
                    thumbs[layer],
                    ("▣ " if layer.locked else "")
                    + layer.name
                    + ("   fx" if layer.effects else "")
                    + ("   ◩" if layer.mask is not None else ""),
                )
                item.setCheckState(Qt.Checked if layer.visible else Qt.Unchecked)
                self.list.addItem(item)
            self.list.setCurrentRow(len(self.doc.layers) - 1 - self.doc.index)
        self.thumbnails = thumbs
        self.properties()
        self.canvas.show_image(self.doc.render())
        self.status()

    def pick(self, row):
        if 0 <= row < len(self.doc.layers):
            self.doc.index = len(self.doc.layers) - row - 1
            self.properties()
            self.canvas.viewport().update()

    def visibility(self, item):
        self.pick(self.list.row(item))
        self.change(visible=item.checkState() == Qt.Checked)

    def properties(self):
        l = self.doc.layer
        for control in [*self.fields.values(), self.blend, self.pixel]:
            control.setEnabled(bool(l and not l.locked))
        if l:
            w, h = l.source().size
            for k, control in self.fields.items():
                with QSignalBlocker(control):
                    control.setValue(
                        getattr(l, k) or {"width": w, "height": h}.get(k, 0)
                    )
            self.blend.setCurrentText(l.blend)
            self.pixel.setChecked(l.pixel)

    def edit_field(self, key, value):
        changes = {key: value}
        if self.link.isChecked() and key in ("width", "height") and self.doc.layer:
            l = self.doc.layer
            w, h = l.source().size
            ratio = (l.width or w) / (l.height or h)
            if key == "width":
                changes["height"] = max(1, round(value / ratio))
            else:
                changes["width"] = max(1, round(value * ratio))
        self.change(**changes)

    def error(self, exc):
        QMessageBox.warning(self, "Pattimage", str(exc) or type(exc).__name__)

    def run(self, fn):
        d = self.doc
        prev = d.state()
        try:
            fn()
            self.refresh()
            d.checkpoint(prev)
        except EDIT_ERRORS as exc:
            d.size, d.layers, d.index, d.selection = prev
            self.refresh()
            self.error(exc)

    def history(self, redo=False):
        self.doc.history(redo)
        self.refresh()

    def change(self, **changes):
        if self.doc.layer and (
            not self.doc.layer.locked or set(changes) <= {"locked", "visible"}
        ):
            self.run(lambda: self.doc.update(**changes))

    def toggle(self, key):
        if self.doc.layer:
            self.change(**{key: not getattr(self.doc.layer, key)})

    def add(self, layer):
        self.run(lambda: self.doc.add(layer))

    def empty(self):
        self.add(Layer("Layer", Image.new("RGBA", self.doc.size)))

    def duplicate(self):
        if self.doc.layer:
            self.add(
                replace(
                    self.doc.layer, name=self.doc.layer.name + " copy", locked=False
                )
            )

    def remove(self):
        d = self.doc
        if d.layer and not d.layer.locked:

            def edit():
                d.layers = d.layers[: d.index] + d.layers[d.index + 1 :]
                d.index = min(d.index, len(d.layers) - 1)

            self.run(edit)

    def reorder(self, step):
        d = self.doc
        if d.layer and not d.layer.locked and 0 <= d.index + step < len(d.layers):

            def edit():
                layers = list(d.layers)
                layers.insert(d.index + step, layers.pop(d.index))
                d.index += step
                d.layers = tuple(layers)

            self.run(edit)

    def rename(self):
        if self.doc.layer:
            name, ok = QInputDialog.getText(
                self, "Layer", "Name", text=self.doc.layer.name
            )
            if ok and name:
                self.change(name=name)

    def center(self):
        if self.doc.layer:
            box = self.canvas.layer_rect()
            self.change(
                x=round((self.doc.size[0] - box.width()) / 2),
                y=round((self.doc.size[1] - box.height()) / 2),
            )

    def select(self, mask, mode="New"):
        self.run(lambda: self.doc.select(mask, mode))

    def alpha(self, index, mode="New"):
        if index >= 0:
            self.select(
                self.doc.layers[index].on_canvas(self.doc.size).getchannel("A"), mode
            )

    def inverse(self):
        if self.doc.selection is not None:
            self.select(ImageOps.invert(self.doc.selection))

    def modify(self, kind):
        if self.doc.selection is not None:
            r, ok = QInputDialog.getInt(self, kind, "Pixels", 5, 1, 128)
            if ok:
                self.select(modify(self.doc.selection, kind, r))

    def delete(self):
        if self.doc.selection is not None:
            self.run(self.doc.delete_pixels)

    def crop(self):
        if self.doc.selection is not None and self.doc.selection.getbbox():
            self.run(lambda: self.doc.crop(self.doc.selection.getbbox()))
            self.canvas.fit()

    def selected_pixels(self):
        d = self.doc
        image = d.layer.on_canvas(d.size)
        if d.selection is not None:
            image.putalpha(ImageChops.multiply(image.getchannel("A"), d.selection))
        return image

    def via(self, cut=False):
        if self.doc.selection is None:
            self.duplicate()
        elif self.doc.layer:

            def edit():
                image = self.selected_pixels()
                if cut:
                    self.doc.delete_pixels()
                self.doc.add(Layer("Selection", image))

            self.run(edit)

    def copy(self, cut=False):
        if self.doc.layer:
            image = self.selected_pixels()
            if image.getbbox():
                QApplication.clipboard().setImage(qt(image.crop(image.getbbox())))
                if cut:
                    self.delete()

    def paste(self):
        image = QApplication.clipboard().image()
        if not image.isNull():
            self.add(Layer("Clipboard", pil(image)))

    def mask(self):
        d = self.doc
        if d.layer:
            selection = (
                d.selection if d.selection is not None else Image.new("L", d.size, 255)
            )
            self.change(mask=d.layer.mask_from_canvas(selection), masked=True)

    def invert_mask(self):
        if self.doc.layer and self.doc.layer.mask is not None:
            self.change(mask=ImageOps.invert(self.doc.layer.mask))

    def apply_mask(self):
        l = self.doc.layer
        if l and l.image is not None and l.mask is not None:
            image = l.image.copy()
            image.putalpha(
                ImageChops.multiply(image.getchannel("A"), l.mask.resize(image.size))
            )
            self.change(image=image, mask=None)

    def paint(self, mask, tool):
        d = self.doc
        if mask is None:
            mask = Image.new("L", d.size, 255)
        if d.selection is not None and mask is not d.selection:
            mask = ImageChops.multiply(mask, d.selection)
        if self.soft.value() < 100:
            mask = mask.filter(
                ImageFilter.GaussianBlur(
                    (100 - self.soft.value()) * self.brush.value() / 400
                )
            )
        mask = mask.point(lambda a: a * self.strength.value() / 100)
        if tool == "Mask brush" and d.layer:
            l = d.layer
            size = l.source().size
            base = l.mask.resize(size) if l.mask else Image.new("L", size, 255)
            self.change(
                mask=Image.composite(
                    Image.new("RGB", size, self.ink.text()).convert("L"),
                    base,
                    l.mask_from_canvas(mask),
                ),
                masked=True,
            )
        elif tool == "Eraser":

            def edit():
                old = d.selection
                d.selection = mask
                d.delete_pixels()
                d.selection = old

            self.run(edit)
        elif not d.layer or d.layer.text:
            self.add(Layer("Paint", rgba(self.ink.text(), mask)))
        else:
            self.change(
                image=Image.alpha_composite(
                    d.layer.image, rgba(self.ink.text(), d.layer.mask_from_canvas(mask))
                )
            )

    def set_color(self, color):
        self.ink.setText(color)
        self.ink.setStyleSheet(f"border-left:18px solid {color}")

    def shape(self, box):
        x, y, u, v = box
        w, h = u - x, v - y
        check_size(w, h)
        im = Image.new("RGBA", (w, h))
        draw = ImageDraw.Draw(im)
        kind = self.shapes.currentText()
        c = self.ink.text()
        bounds = (0, 0, w - 1, h - 1)
        if kind == "Rectangle":
            draw.rectangle(bounds, fill=c)
        elif kind == "Ellipse":
            draw.ellipse(bounds, fill=c)
        elif kind == "Rounded":
            draw.rounded_rectangle(bounds, radius=min(w, h) // 5, fill=c)
        elif kind == "Triangle":
            draw.polygon([(w // 2, 0), (w, h), (0, h)], fill=c)
        else:
            draw.polygon(
                [
                    (0, h * 0.34),
                    (w * 0.6, h * 0.34),
                    (w * 0.6, 0),
                    (w, h * 0.5),
                    (w * 0.6, h),
                    (w * 0.6, h * 0.66),
                    (0, h * 0.66),
                ],
                fill=c,
            )
        self.add(Layer(kind, im, x=x, y=y))

    def text(self, layer=None, pos=None):
        if layer and (layer.image is not None or layer.locked):
            return
        x, y = pos or (50, 50)
        original = layer or Layer("Text", text="Title", x=x, y=y)
        dlg = Text(self, original)
        if dlg.exec():
            try:
                new = replace(original, **dlg.values())
                validate(new)
                if layer:
                    self.change(**dlg.values())
                else:
                    self.add(new)
                self.tool("Move")
            except EDIT_ERRORS as exc:
                self.error(exc)

    def styles(self):
        d = self.doc
        if not d.layer or d.layer.locked:
            return
        original = d.layers

        def preview(effects):
            try:
                d.update(effects=effects, enabled=True)
                self.canvas.show_image(d.render())
            except EDIT_ERRORS as exc:
                self.statusBar().showMessage(str(exc))
            finally:
                d.layers = original

        dialog = Styles(self, d.layer.effects, preview)
        if dialog.exec():
            self.change(effects=dialog.values(), enabled=True)
        else:
            self.refresh()

    def copy_style(self):
        if self.doc.layer:
            self.clipstyle = self.doc.layer.effects

    def paste_style(self):
        if self.clipstyle is not None:
            self.change(effects=self.clipstyle, enabled=True)

    def save_style(self):
        if self.doc.layer:
            name, ok = QInputDialog.getText(self, "Save style", "Name")
            if ok and name:
                styles = json.loads(prefs().value("styles", "{}"))
                styles[name] = self.doc.layer.effects
                prefs().setValue("styles", json.dumps(styles))

    def load_style(self):
        styles = json.loads(prefs().value("styles", "{}"))
        if styles:
            name, ok = QInputDialog.getItem(
                self, "Apply style", "Style", list(styles), 0, False
            )
            if ok:
                self.change(effects=styles[name], enabled=True)
        else:
            QMessageBox.information(self, "Styles", "Save a Layer Style preset first.")

    def outline(self):
        if self.doc.layer:
            self.change(
                effects={**self.doc.layer.effects, "Stroke": STYLES["Stroke"]},
                enabled=True,
            )

    def cutout(self):
        d = self.doc
        if d.layer:
            amount, ok = QInputDialog.getInt(
                self, "Inner Cutout", "Thickness in pixels", 5, 1, 128
            )
            if ok:

                def edit():
                    d.add(
                        replace(d.layer, name=d.layer.name + " outline", locked=False)
                    )
                    d.selection = modify(
                        d.layer.on_canvas(d.size).getchannel("A"), "Contract", amount
                    )
                    d.delete_pixels()
                    d.selection = None

                self.run(edit)

    def adjust(self):
        if self.doc.layer:
            diag = Form(self, "Image adjustments")
            fields = {
                key: diag.add(key.title(), number(getattr(self.doc.layer, key), 0, 300))
                for key in ("brightness", "contrast", "saturation")
            }
            if diag.exec():
                self.change(**{k: w.value() for k, w in fields.items()})

    def filter(self, kind):
        l = self.doc.layer
        if not l or l.image is None:
            return
        image = l.image.convert("RGB")
        if kind == "Sharpen":
            image = image.filter(ImageFilter.SHARPEN)
        elif kind == "Grayscale":
            image = image.convert("L").convert("RGB")
        elif kind == "Invert":
            image = ImageOps.invert(image)
        elif kind == "Pixelate":
            image = image.resize(tuple(max(1, n // 8) for n in image.size)).resize(
                image.size, Image.Resampling.NEAREST
            )
        else:
            image = Image.blend(
                image, Image.effect_noise(image.size, 60).convert("RGB"), 0.15
            )
        image.putalpha(l.image.getchannel("A"))
        self.change(image=image)

    def dirty(self):
        return self.doc.saved != (self.doc.size, self.doc.layers)

    def confirm(self):
        if not self.dirty():
            return True
        box = QMessageBox
        response = box.question(
            self,
            "Save changes?",
            "Save this project before closing?",
            box.Save | box.Discard | box.Cancel,
            box.Save,
        )
        return response == box.Discard or (response == box.Save and self.save())

    def autosave(self):
        if self.dirty() and self.doc.layers:
            try:
                self.recovery.parent.mkdir(parents=True, exist_ok=True)
                self.doc.save(self.recovery, True)
            except EDIT_ERRORS as exc:
                self.statusBar().showMessage("Recovery save failed: " + str(exc))

    def recover(self):
        path, _ = QFileDialog.getOpenFileName(
            self, "Recover project", str(self.recovery.parent), "Recovery (*.pattimage)"
        )
        if path:
            self.open(path, True)

    def closeEvent(self, event):
        if self.confirm():
            self.recovery.unlink(missing_ok=True)
            event.accept()
        else:
            event.ignore()

    def install_doc(self, doc, path=None):
        self.recovery.unlink(missing_ok=True)
        self.doc = doc
        self.path = path
        self.refresh()
        self.canvas.fit()

    def new(self, preset="YouTube Thumbnail"):
        dlg = New(self, preset)
        if dlg.exec() and self.confirm():
            size = dlg.w.value(), dlg.h.value()
            color = dlg.bg.currentText()
            if color == "Custom":
                color = dlg.color.text()
            layers = (
                []
                if color == "Transparent"
                else [Layer("Background", Image.new("RGBA", size, color))]
            )
            self.suggested = Path(dlg.folder.text()) / (
                dlg.name.text().strip() + ".pattimage"
            )
            self.install_doc(Document(size, layers))

    def open(self, path=None, recovery=False):
        if not path:
            path, _ = QFileDialog.getOpenFileName(
                self,
                "Open",
                "",
                "Project or image (*.pattimage *.jpg *.jpeg *.png *.webp *.bmp *.gif *.tif *.tiff)",
            )
        if not path:
            return
        try:
            path = Path(path).resolve()
            if path.suffix.lower() == ".pattimage":
                doc = Document.load(path)
                doc.render()
                if self.confirm():
                    if recovery:
                        doc.saved = None
                    else:
                        remember(path)
                    self.install_doc(doc, None if recovery else path)
            else:
                image = read_image(path)
                if self.confirm():
                    self.suggested = path.with_suffix(".pattimage")
                    self.sources.add(path)
                    self.install_doc(Document(image.size, [Layer(path.stem, image)]))
        except EDIT_ERRORS as exc:
            self.error(exc)

    def template(self, save=False):
        folder = LOCAL / "PattiCreative" / "Templates"
        try:
            folder.mkdir(exist_ok=True, parents=True)
            if save:
                name, _ = QFileDialog.getSaveFileName(
                    self,
                    "Save template",
                    str(folder / "Template.pattimage"),
                    "Template (*.pattimage)",
                )
                if name:
                    path = Path(name).resolve()
                    if path.suffix.lower() != ".pattimage" or path == self.path:
                        raise ValueError("Choose a separate .pattimage file.")
                    self.doc.save(path, recovery=True)
            else:
                name, _ = QFileDialog.getOpenFileName(
                    self, "New from template", str(folder), "Template (*.pattimage)"
                )
                if name:
                    self.open(name, True)
                    if self.path is None:
                        self.suggested = (
                            Path.home()
                            / "Pictures"
                            / (Path(name).stem + " copy.pattimage")
                        )
        except EDIT_ERRORS as exc:
            self.error(exc)

    def save(self, as_new=False):
        path = self.path
        if not path or as_new:
            name, _ = QFileDialog.getSaveFileName(
                self,
                "Save project",
                str(path or self.suggested),
                "Project (*.pattimage)",
            )
            if not name:
                return False
            path = Path(name)
            if path.suffix.lower() != ".pattimage":
                self.error("Choose a .pattimage file.")
                return False
        try:
            self.doc.save(path)
            self.path = path
            remember(path)
            self.recovery.unlink(missing_ok=True)
            self.status()
            return True
        except EDIT_ERRORS as exc:
            self.error(exc)
            return False

    def import_images(self, paths=None):
        if paths is None:
            paths, _ = QFileDialog.getOpenFileNames(
                self,
                "Import layers",
                "",
                "Images (*.png *.jpg *.jpeg *.bmp *.webp *.gif *.tif *.tiff)",
            )
        if paths:

            def edit():
                for path in paths:
                    im = read_image(path)
                    self.sources.add(Path(path).resolve())
                    self.doc.add(
                        Layer(
                            Path(path).stem,
                            im,
                            x=(self.doc.size[0] - im.width) // 2,
                            y=(self.doc.size[1] - im.height) // 2,
                        )
                    )

            self.run(edit)

    def replace_image(self):
        if self.doc.layer and self.doc.layer.image is not None:
            name, _ = QFileDialog.getOpenFileName(
                self, "Replace image", "", "Images (*.png *.jpg *.jpeg *.webp *.bmp)"
            )
            if name:
                try:
                    w, h = self.doc.layer.image.size
                    self.sources.add(Path(name).resolve())
                    self.change(
                        image=read_image(name),
                        width=self.doc.layer.width or w,
                        height=self.doc.layer.height or h,
                    )
                except EDIT_ERRORS as exc:
                    self.error(exc)

    def dragEnterEvent(self, event):
        if event.mimeData().hasUrls():
            event.acceptProposedAction()

    def dropEvent(self, event):
        paths = [
            url.toLocalFile() for url in event.mimeData().urls() if url.isLocalFile()
        ]
        if len(paths) == 1 and paths[0].lower().endswith(".pattimage"):
            self.open(paths[0])
        else:
            self.import_images(paths)

    def preview(self):
        dlg = Form(self, "Thumbnail preview")
        image = self.doc.render()
        for w in (320, 168):
            thumb = image.copy()
            thumb.thumbnail((w, w))
            label = QLabel()
            label.setPixmap(QPixmap.fromImage(qt(thumb)))
            dlg.form.addRow(label)
        dlg.exec()

    def export(self, quick=False):
        kwargs = {}
        if not quick:
            dlg = Form(self, "Export image")
            w = dlg.add("Width", number(self.doc.size[0], 1, 16384))
            h = dlg.add("Height", number(self.doc.size[1], 1, 16384))
            quality = dlg.add("JPEG / WebP quality", number(95, 1, 100))
            trans = dlg.add("Keep transparency", QCheckBox())
            trans.setChecked(True)
            bg = dlg.add("Flatten onto", color_button("#ffffff"))
            if not dlg.exec():
                return
            kwargs = {
                "size": (w.value(), h.value()),
                "quality": quality.value(),
                "transparent": trans.isChecked(),
                "background": bg.text(),
            }
        suggested = (self.path or self.suggested).with_suffix("")
        name, kind = QFileDialog.getSaveFileName(
            self,
            "Export",
            str(suggested) + "-export",
            "PNG (*.png)" if quick else "PNG (*.png);;JPEG (*.jpg);;WebP (*.webp)",
        )
        if name:
            try:
                if not Path(name).suffix:
                    name += "." + kind.split("*.")[1].split(")")[0]
                    if Path(name).exists():
                        raise ValueError(
                            "Choose a new output name or enter the full extension to replace an export."
                        )
                if Path(name).resolve() in self.sources:
                    raise ValueError(
                        "Choose a different output file to protect the source image."
                    )
                self.doc.export(name, **kwargs)
                self.statusBar().showMessage("Exported " + name)
            except EDIT_ERRORS as exc:
                self.error(exc)


if __name__ == "__main__":
    app = QApplication(sys.argv)
    window = Editor()
    if sys.argv[1:] == ["--self-test"]:
        import tempfile

        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "smoke.pattimage"
            window.doc.add(Layer("Test", text="Style", effects=STYLES))
            window.refresh()
            window.doc.save(path)
            doc = Document.load(path)
            doc.export(path.with_suffix(".png"))
            sys.exit(0 if doc.render().getbbox() else 2)
    window.show()
    if len(sys.argv) > 2 and sys.argv[1] == "--preset":
        window.new(sys.argv[2])
    elif len(sys.argv) > 1:
        window.open(sys.argv[1])
    window.canvas.fit()
    sys.exit(app.exec())
