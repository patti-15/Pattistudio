"""Pattimage, offline thumbnail editor."""

import json
import math
import shutil
import subprocess
import sys
import uuid
import weakref
import zipfile
from dataclasses import replace
from pathlib import Path

import numpy as np
import shared
from exchange import SharedImages, folder, send_artwork
from pattimage import adjust, filters, video_cutout
from pattimage.amplify import compute, export_counter
from pattimage.animated_fx import prepare_logo, write_frames
from pattimage.backgrounds import PACK as BACKGROUNDS
from pattimage.backgrounds import make as make_background
from pattimage.canvas import Canvas
from pattimage.dialogs import (
    Amplification,
    AnimatedFrame,
    BoxPicker,
    Bracket,
    BuffNerf,
    Form,
    LogoAnimation,
    New,
    Styles,
    TemplateGallery,
    Text,
)
from pattimage.engine import (
    QUICK_STYLES,
    STYLES,
    Document,
    Layer,
    check_size,
    cutout_mask,
    export_sizes,
    file_signature,
    gradient_mask,
    human_size,
    modify,
    morph,
    new_effect,
    pil,
    qt,
    quick_style,
    read_image,
    rgba,
    thumbnail_preview,
    validate,
    wand,
)
from pattimage.generators import (
    FORMATS,
    VERSUS_FIELDS,
    bracket,
    buff_nerf,
    fill_texts,
    reframe,
)
from pattimage.motion import STYLES as MOTION_STYLES
from pattimage.motion import export_scene
from pattimage.workspace import mount
from PIL import Image, ImageChops, ImageColor, ImageDraw, ImageOps
from PySide6.QtCore import QSignalBlocker, Qt, QTimer, QUrl
from PySide6.QtGui import QDesktopServices, QIcon, QPixmap
from PySide6.QtWidgets import (
    QApplication,
    QCheckBox,
    QFileDialog,
    QGridLayout,
    QHBoxLayout,
    QInputDialog,
    QLabel,
    QLineEdit,
    QListWidgetItem,
    QMainWindow,
    QMessageBox,
    QProgressDialog,
    QPushButton,
    QSlider,
)
from shared import (
    PRESETS,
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


# Canvas Size: where the picture stays when the canvas grows or shrinks
ANCHORS = {"Center": (0.5, 0.5), "Top left": (0, 0), "Top": (0.5, 0), "Top right": (1, 0),
           "Left": (0, 0.5), "Right": (1, 0.5), "Bottom left": (0, 1), "Bottom": (0.5, 1),
           "Bottom right": (1, 1)}



# Plumbing between a menu item and Editor.run; History names the method above.
_PLUMBING = {
    "run", "change", "add", "toggle", "edit", "result", "show", "apply",
    "<lambda>", "accept", "done", "finish", "step", "commit", "edit_field",
}
_HISTORY_NAMES = {
    "empty": "New Layer", "paint": "Brush Stroke", "select": "Selection",
    "alpha": "Select Layer Pixels", "inverse": "Select Inverse",
    "delete": "Delete Pixels", "via": "Layer via Copy", "remove": "Delete Layer",
    "reorder": "Arrange Layer", "turn_layer": "Rotate Layer",
    "canvas_turn": "Rotate Canvas", "fill_gradient": "Gradient",
    "bucket": "Paint Bucket", "cloned": "Clone Stamp", "import_images": "Place",
    "stroke_selection": "Stroke", "color_range": "Color Range",
}


def history_label():
    """Name the edit for the History panel from the Editor method that made it."""
    frame = sys._getframe(2)
    while frame is not None:
        name = frame.f_code.co_name
        if frame.f_code.co_filename == __file__ and name not in _PLUMBING:
            if name == "paint" and frame.f_locals.get("tool") not in (None, "Brush"):
                return str(frame.f_locals["tool"]).title()
            return _HISTORY_NAMES.get(name, name.replace("_", " ").title())
        frame = frame.f_back
    return "Edit"


_FIELD_NAMES = {
    "x": "Move", "y": "Move", "width": "Transform", "height": "Transform",
    "angle": "Rotate", "opacity": "Opacity", "fill": "Fill Opacity",
    "blur": "Layer Blur", "visible": "Visibility", "locked": "Lock Layer",
    "name": "Rename Layer", "blend": "Blend Mode", "flip_x": "Flip Layer",
    "flip_y": "Flip Layer", "effects": "Layer Style", "mask": "Layer Mask",
}

class Editor(QMainWindow):
    def __init__(self):
        super().__init__()
        self.doc = Document((1280, 720))
        self.doc.saved = (self.doc.size, ())
        self.path = None
        self.disk_signature = None
        self.recovery_state = None
        self.suggested = Path.home() / "Pictures" / "Untitled.pattimage"
        self.recovery_dir = shared.LOCAL / "PattiCreative" / "Recovery"
        self.recovery = self.recovery_dir / (uuid.uuid4().hex + ".pattimage")
        self.clipstyle = None
        self.filter_amounts = {}
        # Clone Stamp: Alt-click sets the source; the first stroke after it
        # fixes the offset (Photoshop's "Aligned"), kept for later strokes.
        self.clone_source = None
        self.clone_offset = None
        self.clone_at = None
        self.sources = set()
        self.thumbnails = {}
        self.setStyleSheet(theme())
        self.setWindowIcon(icon())
        self.setAcceptDrops(True)
        self.resize(1320, 830)
        self.canvas = Canvas(self)
        self.tools = {}
        self.make_menus()
        mount(self)
        opts = self.opts
        self.mode = choices(["New", "Add", "Subtract", "Intersect"])
        self.tolerance = number(28, 0, 255)
        self.tolerance.setPrefix("Tolerance  ")
        self.contiguous = QCheckBox("Contiguous")
        self.contiguous.setChecked(True)
        self.brush = number(30, 1, 800)
        self.brush.setPrefix("Size  ")
        self.soft = number(100)
        self.soft.setPrefix("Hardness  ")
        for control in (self.soft, self.brush):
            control.setToolTip("Alt + drag left/right for size, up/down for hardness")
        self.strength = number(100)
        self.strength.setPrefix("Opacity  ")
        self.shapes = choices(["Rectangle", "Ellipse", "Rounded", "Triangle", "Arrow"])
        self.gradient_kind = choices(["Linear", "Radial", "Reflected", "Diamond"])
        self.gradient_reverse = QCheckBox("Reverse")
        self.retouch_mode = choices(adjust.RETOUCH)

        self.options = {}
        for widget, tools in [
            (self.mode, "Rectangle Ellipse Lasso Polygon Wand"),
            (self.tolerance, "Wand Bucket"),
            (self.contiguous, "Wand Bucket"),
            (self.shapes, "Shape"),
            (self.gradient_kind, "Gradient"),
            (self.gradient_reverse, "Gradient"),
            (self.retouch_mode, "Retouch"),
            (self.brush, "Brush Eraser Mask brush Retouch Clone Healing"),
            (self.soft, "Brush Eraser Mask brush Retouch Clone Healing"),
            (self.strength, "Brush Eraser Mask brush Retouch Clone Healing Gradient Bucket"),
        ]:
            self.options[opts.addWidget(widget)] = tools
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
                ("Import layers…", "Ctrl+Shift+O", self.import_images),
                ("Add Shared Image as Layer…", "", self.import_shared),
                ("Save", "Ctrl+S", self.save),
                ("Save As…", "Ctrl+Shift+S", lambda: self.save(True)),
                ("Save as Template…", "", lambda: self.template(True)),
                ("New from Template…", "", self.template),
                ("New from Empatti template…", "", self.builtin_template),
                ("New Buff & Nerf…", "", self.buff_nerf),
                ("New Tournament Bracket…", "", self.new_bracket),
                ("New VS Screen…", "", self.new_versus),
                ("Make another format (Shorts, square)…", "", self.reframe),
                ("Recover autosave…", "", self.recover),
                ("Export…", "Ctrl+Shift+E", self.export),
                ("Quick export PNG", "Ctrl+Alt+E", lambda: self.export(True)),
                ("Send Artwork to Studio", "", self.share_artwork),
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
                ("Clear outside selection", "Ctrl+Shift+X", self.clear_outside),
                (
                    "Fill selection",
                    "Alt+Backspace",
                    lambda: self.paint(self.doc.selection, "Brush"),
                ),
                ("Stroke…", "", self.stroke_selection),
                ("Content-Aware Fill", "Shift+F5", self.content_aware_fill),
                ("Free Transform", "Ctrl+T", lambda: self.tool("Move")),
            ],
        )
        menu(
            "Image",
            [
                ("Image Size…", "Ctrl+Alt+I", self.image_size),
                ("Canvas Size…", "Ctrl+Alt+C", self.canvas_size),
                ("Rotate canvas 90° clockwise", "", lambda: self.canvas_turn(90)),
                ("Rotate canvas 90° counter-clockwise", "", lambda: self.canvas_turn(270)),
                ("Rotate canvas 180°", "", lambda: self.canvas_turn(180)),
                ("Flip canvas horizontal", "", lambda: self.run(lambda: self.doc.flip(True), "Flip Canvas")),
                ("Flip canvas vertical", "", lambda: self.run(lambda: self.doc.flip(False), "Flip Canvas")),
                ("Crop canvas to selection", "", self.crop),
                ("Crop layer to selection (keep canvas)", "", self.clear_outside),
                ("Rotate layer 90° clockwise", "", lambda: self.turn_layer(90)),
                ("Rotate layer 90° counter-clockwise", "", lambda: self.turn_layer(-90)),
                ("Rotate layer 180°", "", lambda: self.turn_layer(180)),
                ("Flip layer horizontal", "", lambda: self.toggle("flip_x")),
                ("Flip layer vertical", "", lambda: self.toggle("flip_y")),
                ("Center layer", "", self.center),
                ("Layer color (live)…", "", self.adjust),
            ],
        )
        adjustments = self.menuBar().actions()[-1].menu().addMenu("Adjustments")
        for kind in adjust.ADJUSTMENTS:
            act = adjustments.addAction(kind + "…", lambda checked=False, k=kind: self.adjustment(k))
            key = {"Levels": "Ctrl+L", "Hue/Saturation": "Ctrl+U", "Curves": "Ctrl+M",
                   "Brightness/Contrast": ""}.get(kind)
            if key:
                act.setShortcut(key)
        adjustments.addSeparator()
        for kind in adjust.QUICK:
            act = adjustments.addAction(kind, lambda checked=False, k=kind: self.adjustment(k, ()))
            key = {"Desaturate": "Ctrl+Shift+U", "Auto Contrast": "Ctrl+Alt+Shift+L",
                   "Auto Tone": "Ctrl+Shift+L", "Auto Color": "Ctrl+Shift+B",
                   "Invert Colors": "Ctrl+I"}[kind]
            act.setShortcut(key)
        self.layer_menu = menu(
            "Layer",
            [
                ("New layer", "Ctrl+Shift+N", self.empty),
                ("New text…", "", self.text),
                ("Edit text…", "", lambda: self.text(self.doc.layer)),
                ("Duplicate", "", self.duplicate),
                ("Duplicate linked", "", self.duplicate_linked),
                ("Add Empatti background…", "", self.add_background),
                ("Add my logo", "", self.add_logo),
                ("Unlink", "", self.unlink),
                ("Layer via Copy", "Ctrl+J", self.via),
                ("Layer via Cut", "Ctrl+Shift+J", lambda: self.via(True)),
                ("Rename…", "", self.rename),
                ("Lock / unlock", "", lambda: self.toggle("locked")),
                ("Replace image…", "", self.replace_image),
                ("Delete layer", "", self.remove),
                ("Merge Down", "Ctrl+E", self.merge_down),
                ("Merge Visible", "Ctrl+Alt+Shift+E", self.merge_visible),
                ("Bring Forward", "Ctrl+]", lambda: self.reorder(1)),
                ("Send Backward", "Ctrl+[", lambda: self.reorder(-1)),
                ("Bring to Front", "Ctrl+Shift+]", lambda: self.reorder(len(self.doc.layers) - 1 - self.doc.index)),
                ("Send to Back", "Ctrl+Shift+[", lambda: self.reorder(-self.doc.index)),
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
                            k: new_effect(k)
                            for k in ("Outer Glow", "Stroke", "Drop Shadow")
                        },
                        enabled=True,
                        ordered=False,
                    ),
                ),
                ("Instant Outline", "", lambda: self.outline()),
                ("Quick style…", "", self.quick_style),
                ("Inner Cutout…", "", self.cutout),
                ("Mask from selection", "", self.mask),
                ("Remove background (auto mask)", "", self.remove_background),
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
                ("Color Range…", "", self.color_range),
                ("Subject", "", self.select_subject),
            ],
        )
        sub = sel.addMenu("Modify")
        for kind in ["Expand", "Contract", "Feather", "Border", "Smooth"]:
            sub.addAction(kind + "…", lambda checked=False, k=kind: self.modify(k))
        menu(
            "Filter",
            [(k + "…", "", lambda t=k: self.filter(t)) for k in filters.FILTERS],
        )
        menu(
            "View",
            [
                ("Fit", "Ctrl+0", self.canvas.fit),
                ("Actual size", "Ctrl+1", self.canvas.actual),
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
        self.opts.setVisible(any(name in names for names in self.options.values()))
        self.canvas.setFocus()
        self.canvas.viewport().update()
        self.status()

    def status(self):
        w, h = self.doc.size
        self.statusBar().showMessage(
            f"   {w} × {h}     RGB / 8     {self.canvas.transform().m11() * 100:.0f}%"
            f"      {self.canvas.tool}     {len(self.doc.layers)} layers"
        )
        self.zoom_label.setText(f"{self.canvas.transform().m11() * 100:.0f}%")
        for ruler in self.rulers:
            ruler.update()
        dirty = self.doc.saved != (self.doc.size, self.doc.layers)
        self.tab.setText(
            self.fontMetrics().elidedText(
                (self.path or self.suggested).stem + (" *" if dirty else ""),
                Qt.ElideMiddle,
                280,
            )
        )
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
                    + ("   🔗" if self.doc.linked(layer) else "")
                    + ("   ◩" if layer.mask is not None else ""),
                )
                item.setCheckState(Qt.Checked if layer.visible else Qt.Unchecked)
                self.list.addItem(item)
            self.list.setCurrentRow(len(self.doc.layers) - 1 - self.doc.index)
        self.thumbnails = thumbs
        self.properties()
        self.show_channels()
        self.show_history()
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
        self.lock.setEnabled(bool(l))
        self.lock.setChecked(bool(l and l.locked))
        with QSignalBlocker(self.opacity_slider):
            self.opacity_slider.setValue(l.opacity if l else 100)
        for control in [
            *self.fields.values(),
            self.blend,
            self.pixel,
            self.opacity_slider,
        ]:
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
        else:
            for k, control in self.fields.items():
                with QSignalBlocker(control):
                    control.setValue(
                        {
                            "width": self.doc.size[0],
                            "height": self.doc.size[1],
                            "fill": 100,
                            "opacity": 100,
                        }.get(k, 0)
                    )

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

    def run(self, fn, label=None):
        d = self.doc
        prev = d.state()
        try:
            fn()
            self.refresh()
            d.checkpoint(prev, label or history_label())
            self.show_history()
        except EDIT_ERRORS as exc:
            d.size, d.layers, d.index, d.selection = prev
            self.refresh()
            self.error(exc)

    def history(self, redo=False):
        self.doc.history(redo)
        self.refresh()

    def history_jump(self, row):
        self.doc.jump(row)
        self.refresh()

    def change(self, history=None, **changes):
        if self.doc.layer and (
            not self.doc.layer.locked or set(changes) <= {"locked", "visible"}
        ):
            label = history or history_label()
            if label == "Edit":
                names = {_FIELD_NAMES.get(k, "Edit") for k in changes}
                label = names.pop() if len(names) == 1 else "Transform"
            self.run(lambda: self.doc.update(**changes), label)

    def toggle(self, key):
        if self.doc.layer:
            self.change(**{key: not getattr(self.doc.layer, key)})

    def add(self, layer):
        label = history_label()
        self.run(lambda: self.doc.add(layer), "Add Layer" if label == "Edit" else label)

    def empty(self):
        self.add(Layer("Layer", Image.new("RGBA", self.doc.size)))

    def duplicate(self):
        if self.doc.layer:
            self.add(
                replace(
                    self.doc.layer, name=self.doc.layer.name + " copy", locked=False,
                    link=""
                )
            )

    def duplicate_linked(self):
        """A copy that keeps following the original's text and style."""
        d = self.doc
        if not d.layer:
            return
        link = d.layer.link or uuid.uuid4().hex[:12]

        def edit():
            layers = list(d.layers)
            layers[d.index] = replace(d.layer, link=link)
            d.layers = tuple(layers)
            d.add(replace(d.layer, name=d.layer.name + " linked", locked=False))

        self.run(edit)

    def add_background(self, name=None):
        """Empatti Background Pack: a drawn background as the bottom layer."""
        if name is None:
            name, ok = QInputDialog.getItem(self, "Empatti background", "Background",
                                            list(BACKGROUNDS), 0, False)
            if not ok:
                return
        d = self.doc

        def edit():
            layer = Layer(f"Background: {name}", make_background(name, d.size))
            d.layers = (layer, *d.layers)
            d.index = 0

        self.run(edit)

    BRAND = "brand.json"

    def brand_logo(self):
        """The logo the owner chose once (Logo animation remembers it)."""
        try:
            data = json.loads((shared.LOCAL / "PattiCreative" / self.BRAND).read_text("utf-8"))
            path = Path(data.get("logo", ""))
            return path if path.is_file() else None
        except (OSError, ValueError):
            return None

    def set_brand_logo(self, path):
        folder = shared.LOCAL / "PattiCreative"
        folder.mkdir(parents=True, exist_ok=True)
        (folder / self.BRAND).write_text(json.dumps({"logo": str(path)}), "utf-8")

    def add_logo(self, path=None):
        """Your logo (dark background removed) in the top-right corner."""
        path = Path(path) if path else self.brand_logo()
        if path is None:
            path, _ = QFileDialog.getOpenFileName(self, "Your logo", str(Path.home()),
                                                  "Images (*.png *.jpg *.jpeg *.webp)")
            if not path:
                return
            path = Path(path)
            self.set_brand_logo(path)
        try:
            logo = prepare_logo(Image.open(path))
        except EDIT_ERRORS as exc:
            self.error(exc)
            return
        d = self.doc
        width = max(16, round(d.size[0] * 0.18))
        logo = logo.resize((width, max(1, round(logo.height * width / logo.width))),
                           Image.Resampling.LANCZOS)
        margin = round(d.size[0] * 0.025)

        def edit():
            layer = Layer("Logo", logo, x=d.size[0] - logo.width - margin, y=margin)
            d.layers = (*d.layers, layer)
            d.index = len(d.layers) - 1

        self.run(edit)

    def _announce_clip(self, result):
        """Where the clip went, and how to use it in Patti'studio."""
        box = QMessageBox(self)
        box.setWindowTitle("Clip ready")
        box.setText(f"Saved {Path(result).name}.\n\nIn Patti'studio, drag it onto a video track "
                    "above your footage: the transparent parts show the video under it.")
        show = box.addButton("Show in folder", QMessageBox.ActionRole)
        box.addButton(QMessageBox.Ok)
        box.exec()
        if box.clickedButton() is show:
            QDesktopServices.openUrl(QUrl.fromLocalFile(str(Path(result).parent)))

    def _render_clip(self, frames, total, out, fps, label):
        """Frames -> transparent .mov next to `out` (PNG frames without ffmpeg)."""
        out = Path(out)
        work = out.with_name(out.stem + " frames")
        progress = QProgressDialog(label, "Cancel", 0, total, self)
        progress.setWindowModality(Qt.WindowModal)
        progress.setMinimumDuration(300)

        def step(done, count):
            progress.setMaximum(max(count, done))
            progress.setValue(done)
            QApplication.processEvents()
            return not progress.wasCanceled()

        try:
            write_frames(frames, work, step, total)
            ffmpeg = video_cutout.find_ffmpeg(shared.ROOT)
            result = video_cutout.pack(work, fps, out, ffmpeg) if ffmpeg else work
        except InterruptedError:
            shutil.rmtree(work, ignore_errors=True)
            return None
        except (*EDIT_ERRORS, subprocess.CalledProcessError) as exc:
            self.error(exc)
            return None
        finally:
            progress.close()
        if result == out:
            shutil.rmtree(work, ignore_errors=True)
        self.statusBar().showMessage(f"Wrote {Path(result).name}", 6000)
        return result

    def animated_frame(self, effect=None, out=None, picture=None):
        """Electric or fire frame around the selected layer, as a looping clip."""
        if picture is None:
            layer = self.doc.layer
            if layer is None:
                self.error(ValueError("Select the layer to put a frame around."))
                return None
            picture = layer.render(False)[0]
        dlg = AnimatedFrame(self, picture)
        if effect:
            dlg.effect.setCurrentText(effect)
        interactive = out is None
        if out is None:
            if not dlg.exec():
                return None
            base = self.doc.layer.name if self.doc.layer else "Picture"
            name = f"{base} {dlg.effect.currentText().lower()} frame"
            out, _ = QFileDialog.getSaveFileName(self, "Save animated frame",
                                                 str(Path.home() / "Videos" / f"{name}.mov"),
                                                 "Video with transparency (*.mov)")
            if not out:
                return None
        frames, total = dlg.frames()
        fps = int(dlg.fps.currentText())
        dlg.deleteLater()
        result = self._render_clip(frames, total, out, fps, "Drawing the animated frame…")
        if result and interactive:
            self._announce_clip(result)
        return result

    def logo_animation(self, out=None, logo=None, style=None):
        """Logo stinger for cuts or a corner watermark, as a transparent clip."""
        dlg = LogoAnimation(self, logo or self.brand_logo() or "")
        if style:
            dlg.style.setCurrentText(style)
        interactive = out is None
        if out is None:
            if not dlg.exec():
                return None
            out, _ = QFileDialog.getSaveFileName(
                self, "Save logo animation",
                str(Path.home() / "Videos" / f"Logo {dlg.style.currentText().lower()}.mov"),
                "Video with transparency (*.mov)")
            if not out:
                return None
        try:
            frames, total = dlg.frames()
        except EDIT_ERRORS as exc:
            self.error(exc)
            return None
        self.set_brand_logo(Path(dlg.path.text().strip()))
        fps = int(dlg.fps.currentText())
        dlg.deleteLater()
        result = self._render_clip(frames, total, out, fps, "Animating the logo…")
        if result and interactive:
            self._announce_clip(result)
        return result

    def quick_style(self, name=None):
        """One-click Empatti look (gold, neon, ice, fire, electric, Death
        Knight) for the selected layer; Layer Style edits it afterwards."""
        if self.doc.layer is None:
            return
        if name is None:
            name, ok = QInputDialog.getItem(self, "Quick style", "Look", list(QUICK_STYLES), 0, False)
            if not ok:
                return
        self.change(effects=quick_style(name, self.doc.size[1]), enabled=True, ordered=True)

    def unlink(self):
        if self.doc.layer and self.doc.layer.link:
            self.run(lambda: self.doc.update(link=""))

    def remove(self):
        d = self.doc
        if d.layer and not d.layer.locked:

            def edit():
                d.layers = d.layers[: d.index] + d.layers[d.index + 1 :]
                d.index = min(d.index, len(d.layers) - 1)

            self.run(edit)

    def reorder(self, step):
        d = self.doc
        if step and d.layer and not d.layer.locked and 0 <= d.index + step < len(d.layers):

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
        """Copy the selected pixels. Cut (owner request 2026-12-16) also keeps
        only the selected area on the layer: everything outside it becomes
        transparent, so the cut-out stays where it was."""
        if self.doc.layer:
            image = self.selected_pixels()
            if image.getbbox():
                QApplication.clipboard().setImage(qt(image.crop(image.getbbox())))
                if cut:
                    self.clear_outside()

    def clear_outside(self):
        d = self.doc
        if d.selection is None or not d.layer or d.layer.locked:
            return

        def edit():
            old = d.selection
            d.selection = ImageOps.invert(old)
            d.delete_pixels()
            d.selection = old

        self.run(edit)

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

    def remove_background(self):
        """Cut the character out with an automatic mask (GrabCut, on this
        computer). Non-destructive: the result is the layer's mask, which the
        mask brush can fix and Remove mask undoes. A selection around the
        character helps."""
        d = self.doc
        l = d.layer
        if not l or l.image is None or l.locked:
            return
        hint = l.mask_from_canvas(d.selection) if d.selection is not None else None
        QApplication.setOverrideCursor(Qt.WaitCursor)
        try:
            mask = cutout_mask(l.source(), hint)
        except EDIT_ERRORS as exc:
            self.error(exc)
            return
        finally:
            QApplication.restoreOverrideCursor()
        self.change(mask=mask, masked=True)
        self.statusBar().showMessage(
            "Background removed with a mask: paint the mask to fix edges, Remove mask to undo.",
            6000)

    def select_subject(self):
        """Select > Subject: select the main character of the current layer
        (the same on-device cutout as Remove background, as a selection)."""
        d = self.doc
        l = d.layer
        if not l or l.image is None:
            self.statusBar().showMessage("Pick an image layer first", 4000)
            return
        hint = l.mask_from_canvas(d.selection) if d.selection is not None else None
        QApplication.setOverrideCursor(Qt.WaitCursor)
        try:
            mask = cutout_mask(l.source(), hint)
        except EDIT_ERRORS as exc:
            self.error(exc)
            return
        finally:
            QApplication.restoreOverrideCursor()
        shape = replace(l, mask=mask, masked=True, effects={}, opacity=100, fill=100,
                        visible=True, blur=0)
        self.select(shape.on_canvas(d.size).getchannel("A"))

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

    def paint(self, mask, tool, ready=False, clip=True):
        """Paints `mask` (canvas sized) with the tool. A brush stroke comes
        `ready`, with hardness and opacity already in it; a fill gets the
        opacity here."""
        d = self.doc
        if mask is None:
            mask = Image.new("L", d.size, 255)
        if clip and d.selection is not None and mask is not d.selection:
            mask = ImageChops.multiply(mask, d.selection)
        if not ready:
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
        elif tool == "Clone":
            l = d.layer
            if not l or l.image is None or l.locked or self.clone_offset is None:
                return
            self.change("Clone Stamp", image=filters.within(l.image, self.cloned(l), l.mask_from_canvas(mask)))
        elif tool == "Healing":
            l = d.layer
            if not l or l.image is None or l.locked:
                return
            local = l.mask_from_canvas(mask)
            self.change("Spot Healing", image=adjust.heal(l.image, local))
        elif tool == "Retouch":
            l = d.layer
            if not l or l.image is None or l.locked:
                return
            local = l.mask_from_canvas(mask)
            mode = self.retouch_mode.currentText()
            self.change(mode, image=filters.within(l.image, adjust.retouch(l.image, mode), local))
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
        from PySide6.QtGui import QColor

        for b in [self.ink, self.chip]:
            b.setStyleSheet(
                f"background:{color}; color:transparent; border:1px solid #aaa; border-radius:4px; padding:0;"
            )
            b.setToolTip("Foreground " + color)
        hue = QColor(color).hue()
        if hue >= 0:
            self.spectrum.hue = hue
        self.spectrum.update()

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

    def styles(self, *, glow=None):
        d = self.doc
        if not d.layer or d.layer.locked:
            return
        original = d.layers

        def preview(effects):
            try:
                d.update(effects=effects, enabled=True, ordered=True)
                self.canvas.show_image(d.render())
            except EDIT_ERRORS as exc:
                self.statusBar().showMessage(str(exc))
            finally:
                d.layers = original

        dialog = Styles(
            self, d.layer.effects, preview, d.layer.ordered, d.size[1]
        )
        if glow:
            for row, (key, _fx) in enumerate(dialog.items):
                if key.split(" #")[0] == glow:
                    dialog.names.setCurrentRow(row)
                    dialog.names.item(row).setCheckState(Qt.Checked)
                    break
            else:
                dialog.add_effect(glow)
        if dialog.exec():
            self.change(effects=dialog.values(), enabled=True, ordered=True)
        else:
            self.refresh()

    def copy_style(self):
        if self.doc.layer:
            self.clipstyle = (self.doc.layer.effects, self.doc.layer.ordered)

    def paste_style(self):
        if self.clipstyle is not None:
            effects, ordered = self.clipstyle
            self.change(effects=effects, enabled=True, ordered=ordered)

    def save_style(self):
        if self.doc.layer:
            name, ok = QInputDialog.getText(self, "Save style", "Name")
            if ok and name:
                styles = json.loads(prefs().value("styles", "{}"))
                # Ordered styles keep their order: the dialog writes keys in
                # drawing order, and presets are applied as ordered.
                styles[name] = self.doc.layer.effects
                prefs().setValue("styles", json.dumps(styles))

    def load_style(self):
        styles = json.loads(prefs().value("styles", "{}"))
        if styles:
            name, ok = QInputDialog.getItem(
                self, "Apply style", "Style", list(styles), 0, False
            )
            if ok:
                self.change(effects=styles[name], enabled=True, ordered=True)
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

    def set_clone_source(self, pos):
        self.clone_source = pos
        self.clone_offset = None
        self.canvas.viewport().update()

    def start_clone(self, pos):
        if self.clone_offset is None:
            sx, sy = self.clone_source
            self.clone_offset = (sx - pos[0], sy - pos[1])
        self.clone_at = pos

    def clone_point(self):
        """Where the copy comes from now (the source crosshair)."""
        if self.clone_source is None:
            return None
        if self.clone_offset is None:
            return self.clone_source
        at = self.canvas.cursor_at
        if at is None:
            return None
        return at.x() + self.clone_offset[0], at.y() + self.clone_offset[1]

    def cloned(self, layer):
        """The layer's own pixels moved by the clone offset (canvas pixels
        turned into the layer's: its scale, rotation and flips)."""
        image = layer.image
        w, h = layer.width or image.width, layer.height or image.height
        dx, dy = self.clone_offset
        a = math.radians(-layer.angle)
        dx, dy = dx * math.cos(a) - dy * math.sin(a), dx * math.sin(a) + dy * math.cos(a)
        dx, dy = dx * image.width / w, dy * image.height / h
        if layer.flip_x:
            dx = -dx
        if layer.flip_y:
            dy = -dy
        out = Image.new("RGBA", image.size)
        out.paste(image, (-round(dx), -round(dy)))
        return out

    def stroke_selection(self, width=None, where=None):
        """Edit > Stroke: a line of the foreground colour round the selection
        (inside, centred on or outside its edge)."""
        sel = self.doc.selection
        if sel is None or not sel.getbbox():
            return
        if width is None:
            diag = Form(self, "Stroke")
            size = diag.add("Width", number(4, 1, 250))
            size.setSuffix(" px")
            place = diag.add("Location", choices(["Inside", "Center", "Outside"], "Center"))
            if not diag.exec():
                return
            width, where = size.value(), place.currentText()
        if where == "Inside":
            ring = ImageChops.subtract(sel, morph(sel, -width))
        elif where == "Outside":
            ring = ImageChops.subtract(morph(sel, width), sel)
        else:
            ring = ImageChops.subtract(morph(sel, (width + 1) // 2), morph(sel, -(width // 2)))
        self.paint(ring, "Brush", clip=False)

    def content_aware_fill(self):
        """Edit > Content-Aware Fill: replace the selection on the current
        layer with what surrounds it (remove a watermark, a HUD element)."""
        d, l = self.doc, self.doc.layer
        if d.selection is None or not d.selection.getbbox():
            self.statusBar().showMessage("Select what to remove first", 4000)
            return
        if not l or l.image is None or l.locked:
            self.statusBar().showMessage("Pick an unlocked image layer", 4000)
            return
        self.change("Content-Aware Fill", image=adjust.heal(l.image, l.mask_from_canvas(d.selection)))

    def color_range(self, fuzziness=None):
        """Select > Color Range: every pixel of the layer close to the
        foreground colour (Fuzziness 0..200, as in Photoshop)."""
        l = self.doc.layer
        if not l:
            return
        if fuzziness is None:
            fuzziness, ok = QInputDialog.getInt(self, "Color Range", "Fuzziness", 40, 0, 200)
            if not ok:
                return
        picture = np.asarray(l.on_canvas(self.doc.size)).astype("int16")
        target = np.array(ImageColor.getrgb(self.ink.text())[:3], "int16")
        distance = np.abs(picture[..., :3] - target).max(axis=2)
        # soft edge like Photoshop: full inside the fuzziness, fading to twice it
        amount = np.clip((2 * fuzziness - distance) / max(fuzziness, 1), 0, 1) * (picture[..., 3] > 0)
        self.select(Image.fromarray(np.round(amount * 255).astype("uint8"), "L"), self.mode.currentText())

    def turn_layer(self, degrees):
        """Layer rotation by a quarter or half turn (round its centre)."""
        if self.doc.layer:
            self.change(angle=(self.doc.layer.angle + degrees + 180) % 360 - 180)

    def fill_gradient(self, start, end):
        """Gradient tool: the foreground colour fading to clear along the
        dragged line, on the layer (inside the selection when there is one)."""
        mask = gradient_mask(self.doc.size, start, end, self.gradient_kind.currentText(),
                             self.gradient_reverse.isChecked())
        self.paint(mask, "Brush")

    def bucket(self, pos):
        """Paint Bucket: fills the area of similar colour round the click."""
        d = self.doc
        if not d.layer or d.layer.locked:
            return
        area = wand(d.layer.on_canvas(d.size), pos, self.tolerance.value(), self.contiguous.isChecked())
        self.paint(area, "Brush")

    def canvas_turn(self, turn):
        self.run(lambda: self.doc.rotate(turn))
        self.canvas.fit()

    def image_size(self, size=None):
        """Image > Image Size: resamples every layer with the canvas."""
        d = self.doc
        if size is None:
            diag = Form(self, "Image Size")
            w = diag.add("Width", number(d.size[0], 1, 16384))
            h = diag.add("Height", number(d.size[1], 1, 16384))
            w.setSuffix(" px")
            h.setSuffix(" px")
            keep = diag.add("", QCheckBox("Constrain proportions"))
            keep.setChecked(True)
            ratio = d.size[1] / d.size[0]
            w.valueChanged.connect(lambda v: keep.isChecked() and h.setValue(max(1, round(v * ratio))))
            if not diag.exec():
                return
            size = w.value(), h.value()
        if tuple(size) != d.size:
            self.run(lambda: d.image_size(*size))
            self.canvas.fit()

    def canvas_size(self, size=None, anchor="Center"):
        """Image > Canvas Size: more (or less) room round the picture; the
        layers keep their size."""
        d = self.doc
        if size is None:
            diag = Form(self, "Canvas Size")
            w = diag.add("Width", number(d.size[0], 1, 16384))
            h = diag.add("Height", number(d.size[1], 1, 16384))
            w.setSuffix(" px")
            h.setSuffix(" px")
            where = diag.add("Anchor", choices(ANCHORS))
            if not diag.exec():
                return
            size, anchor = (w.value(), h.value()), where.currentText()
        if tuple(size) != d.size:
            self.run(lambda: d.canvas_size(*size, ANCHORS[anchor]))
            self.canvas.fit()

    def merge_down(self):
        d = self.doc
        if d.index >= 1 and not d.layer.locked and not d.layers[d.index - 1].locked:
            self.run(d.merge_down)

    def merge_visible(self):
        self.run(self.doc.merge_visible)

    def adjustment(self, kind, values=None):
        """Image > Adjustments: changes the layer's pixels with a live preview
        (only inside the selection when there is one). `values` given
        (tests, scripts, the quick ones) applies them without the dialog."""
        l = self.doc.layer
        if not l or l.image is None or l.locked:
            return
        d = self.doc
        mask = l.mask_from_canvas(d.selection) if d.selection is not None else None

        def result(vals):
            return filters.within(l.image, adjust.apply(l.image, kind, vals), mask)

        if values is None:
            settings = adjust.ADJUSTMENTS[kind]
            remembered = self.filter_amounts.get(kind, [s[3] for s in settings])
            values = self.live_dialog(kind, [(s[0], "", s[1], s[2], v) for s, v in zip(settings, remembered)],
                                      lambda vals: result(vals))
            if values is None:
                return
            self.filter_amounts[kind] = values
        self.change(kind, image=result(values))

    def live_dialog(self, title, settings, compute):
        """A dialog with a slider per setting (label, unit, low, high, value)
        and a live preview of `compute(values)` on the current layer; the
        chosen values, or None when cancelled."""
        d = self.doc
        diag = Form(self, title)
        boxes = []
        for label, unit, low, high, value in settings:
            box = diag.add(label, number(value, low, high))
            box.setSuffix(unit)
            box.setKeyboardTracking(True)
            slider = QSlider(Qt.Horizontal)
            slider.setRange(low, high)
            slider.setValue(value)
            diag.form.addRow("", slider)
            slider.valueChanged.connect(box.setValue)
            box.valueChanged.connect(slider.setValue)
            boxes.append(box)
        preview = diag.add("", QCheckBox("Preview"))
        preview.setChecked(True)
        timer = QTimer(diag)
        timer.setSingleShot(True)

        def show():
            if not preview.isChecked():
                self.canvas.show_image(d.render())
                return
            layers = d.layers
            try:
                d.update(image=compute([b.value() for b in boxes]))
                self.canvas.show_image(d.render())
            finally:
                d.layers = layers

        timer.timeout.connect(show)
        for b in boxes:
            b.valueChanged.connect(lambda *_: timer.start(120))
        preview.toggled.connect(lambda *_: timer.start(0))
        timer.start(0)
        accepted = diag.exec()
        timer.stop()
        if not accepted:
            self.canvas.show_image(d.render())
            return None
        return [b.value() for b in boxes]

    def filter(self, kind, amount=None, angle=0):
        """Photoshop-style filter: a dialog with the filter's amount and a live
        preview on the canvas; only the selection is changed when there is
        one. `amount` given (tests, scripts) applies it without the dialog."""
        l = self.doc.layer
        if not l or l.image is None or l.locked:
            return
        d = self.doc
        mask = l.mask_from_canvas(d.selection) if d.selection is not None else None

        def result(value, turn):
            return filters.within(l.image, filters.apply(l.image, kind, value, turn), mask)

        if amount is None:
            setting, unit, low, high, default = filters.FILTERS[kind]
            diag = Form(self, kind)
            value = diag.add(setting, number(self.filter_amounts.get(kind, default), low, high))
            value.setSuffix(unit)
            value.setKeyboardTracking(True)
            slider = QSlider(Qt.Horizontal)
            slider.setRange(low, high)
            slider.setValue(value.value())
            diag.form.addRow("", slider)
            slider.valueChanged.connect(value.setValue)
            value.valueChanged.connect(slider.setValue)
            direction = None
            if kind == "Motion Blur":
                direction = diag.add("Angle", number(0, -180, 180))
                direction.setSuffix("°")
            preview = diag.add("", QCheckBox("Preview"))
            preview.setChecked(True)
            timer = QTimer(diag)
            timer.setSingleShot(True)

            def show():
                if not preview.isChecked():
                    self.canvas.show_image(d.render())
                    return
                layers = d.layers
                try:
                    d.update(image=result(value.value(), direction.value() if direction else 0))
                    self.canvas.show_image(d.render())
                finally:
                    d.layers = layers

            timer.timeout.connect(show)
            for w in (value, preview) + ((direction,) if direction else ()):
                signal = w.toggled if w is preview else w.valueChanged
                signal.connect(lambda *_: timer.start(120))
            timer.start(0)
            accepted = diag.exec()
            timer.stop()
            if not accepted:
                self.canvas.show_image(d.render())
                return
            amount = value.value()
            angle = direction.value() if direction else 0
            self.filter_amounts[kind] = amount
        self.change(kind, image=result(amount, angle))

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

    def clear_recovery(self):
        self.recovery_state = None
        try:
            self.recovery.unlink(missing_ok=True)
        except OSError as exc:
            self.statusBar().showMessage("Could not clear the recovery copy: " + str(exc))

    def autosave(self):
        if not self.dirty():
            if self.recovery_state is not None:
                self.clear_recovery()
            return
        # A layer edit replaces its immutable record. Selection and active row
        # are transient and do not require recompressing the project.
        state = self.doc.size, tuple(weakref.ref(layer) for layer in self.doc.layers)
        try:
            if self.recovery_state == state and self.recovery.is_file():
                return
            self.recovery.parent.mkdir(parents=True, exist_ok=True)
            self.doc.save(self.recovery, True)
            self.recovery_state = state
        except EDIT_ERRORS as exc:
            self.statusBar().showMessage("Recovery save failed: " + str(exc))

    def is_recovery_file(self, path):
        resolved = Path(path).resolve()
        return (
            resolved == self.recovery.resolve()
            or resolved.parent == self.recovery_dir.resolve()
        )

    def recover(self):
        path, _ = QFileDialog.getOpenFileName(
            self, "Recover project", str(self.recovery.parent), "Recovery (*.pattimage)"
        )
        if path:
            self.open(path, True)

    def close_document(self):
        if self.confirm():
            self.suggested = Path.home() / "Pictures" / "Untitled.pattimage"
            doc = Document((1280, 720))
            doc.saved = (doc.size, ())
            self.install_doc(doc)

    def closeEvent(self, event):
        if self.confirm():
            self.clear_recovery()
            event.accept()
        else:
            event.ignore()

    def install_doc(self, doc, path=None, signature=None):
        self.clear_recovery()
        self.doc = doc
        self.path = path
        self.disk_signature = signature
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
                # The file picker, drag-and-drop and launcher all reach this path.
                recovery = recovery or self.is_recovery_file(path)
                signature = file_signature(path)
                doc = Document.load(path)
                doc.render()
                if file_signature(path) != signature:
                    raise ValueError("The project changed while opening. Reopen it to load the latest version.")
                # Saving the current document in the confirmation dialog clears
                # its recovery file. Preserve the snapshot being opened.
                previous = self.recovery
                if path == previous.resolve():
                    self.recovery = previous.with_name(uuid.uuid4().hex + ".pattimage")
                if not self.confirm():
                    self.recovery = previous
                    return
                # Save or Save As may have replaced the file we just loaded.
                current = file_signature(path)
                if current != signature:
                    if self.path == path and self.disk_signature == current and not self.dirty():
                        return
                    raise ValueError(
                        "The project changed during confirmation. Reopen it to load the latest version."
                    )
                if recovery:
                    doc.saved = None
                    self.suggested = (
                        Path.home() / "Pictures" / (path.stem + " recovered.pattimage")
                    )
                    self.install_doc(doc)
                else:
                    remember(path)
                    self.install_doc(doc, path, signature)
            else:
                image = read_image(path)
                if self.confirm():
                    self.suggested = path.with_suffix(".pattimage")
                    if path.parent in (folder().resolve(), folder(True).resolve()):
                        self.suggested = Path.home() / "Pictures" / self.suggested.name
                    self.sources.add(path)
                    self.install_doc(Document(image.size, [Layer(path.stem, image)]))
        except EDIT_ERRORS as exc:
            self.error(exc)

    def template(self, save=False):
        folder = shared.LOCAL / "PattiCreative" / "Templates"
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
                    if self.is_recovery_file(path):
                        raise ValueError("Save templates outside the recovery folder.")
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

    def animate(self):
        """Kapağı hareketlendir: every visible layer becomes its own track of a
        Patti'studio scene with editable keyframes (nothing is flattened)."""
        if not self.doc.layers:
            return
        name = (self.path or self.suggested).stem
        dlg = Form(self, "Animate in Studio")
        seconds = dlg.add("Length (s)", number(4, 1, 60))
        fps = dlg.add("Frame rate", choices(["30", "60"], "30"))
        style = dlg.add("Motion", choices(list(MOTION_STYLES), "Smooth"))
        style.setToolTip("Smooth, Snappy (fast stop), Bounce or Elastic landings")
        sweep = dlg.add("Light sweep at the end", QCheckBox())
        if not dlg.exec():
            return
        start = str(Path.home() / "Videos" / f"{name} Motion")
        folder = QFileDialog.getExistingDirectory(self, "Folder for the scene", start)
        if not folder:
            return
        try:
            path = export_scene(self.doc, folder, name, int(fps.currentText()),
                                float(seconds.value()), style.currentText(),
                                sweep.isChecked())
        except EDIT_ERRORS as exc:
            self.error(exc)
            return
        self.statusBar().showMessage(f"Wrote {path.name}: each layer is a track.", 6000)
        if not launch(self, "studio", path):
            QMessageBox.information(
                self, "Animate in Studio",
                f"Open this file in Patti'studio:\n{path}")

    def cut_out_video(self, path=None, box=None, out=None):
        """A moving character without its background, as a clip with
        transparency for Patti'studio (video_cutout.py, all local)."""
        interactive = path is None
        if path is None:
            path, _ = QFileDialog.getOpenFileName(
                self, "Video with the character", str(Path.home() / "Videos"),
                "Videos (*.mp4 *.mkv *.mov *.avi *.webm)")
            if not path:
                return None
        try:
            frame = video_cutout.first_frame(path)
        except EDIT_ERRORS as exc:
            self.error(exc)
            return None
        aura = "None"
        if box is None:
            picker = BoxPicker(self, frame)
            if not picker.exec():
                return None
            aura = picker.aura.currentText()
            try:
                box = picker.box()
            except EDIT_ERRORS as exc:
                self.error(exc)
                return None
        source = Path(path)
        out = Path(out) if out else source.with_name(source.stem + " cutout.mov")
        import tempfile
        # Patti'studio: clean up only the scratch directory created by this job.
        work = result = None
        progress = QProgressDialog("Cutting out the character…", "Cancel", 0, 100, self)
        progress.setWindowModality(Qt.WindowModal)
        progress.setMinimumDuration(300)

        def step(done, total):
            progress.setMaximum(max(total, done))
            progress.setValue(done)
            QApplication.processEvents()
            return not progress.wasCanceled()

        try:
            work = Path(tempfile.mkdtemp(prefix="patti-cut-", dir=out.parent))
            frames, fps, _count = video_cutout.cut_out(path, box, work, step, aura=aura)
            ffmpeg = video_cutout.find_ffmpeg(shared.ROOT)
            if ffmpeg:
                packed = video_cutout.pack(frames, fps, work / "clip.mov", ffmpeg)
            else:
                packed = frames
                out = out.with_name(out.stem + " frames")
            target = out
            index = 2
            while target.exists():
                target = out.with_name(f"{out.stem} ({index}){out.suffix}")
                index += 1
            result = packed.rename(target)
        except InterruptedError:
            return None
        except (*EDIT_ERRORS, subprocess.CalledProcessError) as exc:
            self.error(exc)
            return None
        finally:
            progress.close()
            if work is not None:
                shutil.rmtree(work, ignore_errors=True)
        self.statusBar().showMessage(f"Wrote {Path(result).name}", 6000)
        if interactive:
            self._announce_clip(result)
        return result

    def amplification(self):
        """Counter overlay for Patti'studio from amplification events."""
        dlg = Amplification(self)
        if not dlg.exec():
            return
        try:
            fps = int(dlg.fps.currentText())
            states = compute(dlg.events(), dlg.start.value(), fps)
            folder = QFileDialog.getExistingDirectory(
                self, "Folder for the counter", str(Path.home() / "Videos"))
            if not folder:
                return
            path = export_counter(states, Path(folder) / "Amplification Counter",
                                  dlg.video_size(), fps, corner=dlg.corner.currentText())
        except EDIT_ERRORS as exc:
            self.error(exc)
            return
        QMessageBox.information(
            self, "Amplification Counter",
            "Put this clip on a track above the gameplay in Patti'studio "
            f"(drag it in or File > Open):\n{path}")

    def buff_nerf(self):
        """Buff & Nerf generator: skill rows -> editable layers."""
        dlg = BuffNerf(self)
        if not dlg.exec():
            return
        try:
            layers = buff_nerf(dlg.rows(), (1280, 720), dlg.title.text().strip(),
                               dlg.subtitle.text().strip())
            for path in {r.icon for r in dlg.rows() if r.icon}:
                self.sources.add(Path(path).resolve())
            self.install_doc(Document((1280, 720), layers))
        except EDIT_ERRORS as exc:
            self.error(exc)

    def new_bracket(self):
        """Tournament bracket (BO3 / BO5) from players and scores."""
        dlg = Bracket(self)
        if not dlg.exec():
            return
        try:
            players, scores, best_of, title = dlg.values()
            self.install_doc(Document((1280, 720), bracket(players, scores, best_of,
                                                           (1280, 720), title or "TOURNAMENT")))
        except EDIT_ERRORS as exc:
            self.error(exc)

    def reframe(self, name=None):
        """The current design as a Shorts / square cover, in a new document
        (the original stays as it is: save it first)."""
        if name is None:
            name, ok = QInputDialog.getItem(self, "Make another format", "Format", list(FORMATS), 0,
                                            False)
            if not ok:
                return
            if not self.confirm():
                return
        d = self.doc
        try:
            layers = reframe(d.layers, d.size, FORMATS[name], d.render())
            self.install_doc(Document(FORMATS[name], layers))
        except EDIT_ERRORS as exc:
            self.error(exc)

    def new_versus(self):
        """Tournament VS template filled from the players' names, classes and
        books (the template's own texts are the defaults)."""
        path = shared.ASSETS / "templates" / "Tournament VS.pattimage"
        if not path.is_file():
            QMessageBox.information(self, "VS screen", "The Tournament VS template is missing.")
            return
        dlg = Form(self, "VS screen")
        boxes = [(old, dlg.add(label, QLineEdit(old))) for label, old in VERSUS_FIELDS]
        if not dlg.exec():
            return
        try:
            doc = Document.load(path)
            values = {old: box.text().strip() or old for old, box in boxes}
            doc = Document(doc.size, fill_texts(doc.layers, values, doc.size[0]))
            self.install_doc(doc)
        except EDIT_ERRORS as exc:
            self.error(exc)

    def builtin_template(self, name=None):
        """Thumbnail templates shipped with Pattimage (Empatti brief): every
        part is a layer; gray boxes are placeholders for Replace image."""
        folder = shared.ASSETS / "templates"
        if not any(folder.glob("*.pattimage")):
            QMessageBox.information(self, "Templates", "No built-in templates were found.")
            return
        if name is None:
            gallery = TemplateGallery(self, folder)
            chosen = gallery.path() if gallery.exec() else None
            gallery.deleteLater()
            name = chosen.stem if chosen else None
        if name:
            self.open(str(folder / f"{name}.pattimage"), True)
            if self.path is None:
                self.suggested = Path.home() / "Pictures" / f"{name}.pattimage"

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
            # Resolve like open() does, so a short (8.3) or linked folder name
            # still matches the project that was just saved.
            path = Path(name).resolve()
            if path.suffix.lower() != ".pattimage":
                self.error("Choose a .pattimage file.")
                return False
        try:
            if self.is_recovery_file(path):
                raise ValueError("Choose a project location outside the recovery folder.")
            expected = self.disk_signature if path == self.path else None
            self.doc.save(path, expected=expected)
            self.path = path
            self.disk_signature = file_signature(path)
            remember(path)
            self.clear_recovery()
            self.status()
            return True
        except EDIT_ERRORS as exc:
            self.error(exc)
            return False

    def thumbnail_from(self, filename):
        try:
            path = Path(filename).resolve()
            image = read_image(path)
            width, height = PRESETS["YouTube Thumbnail"]
            scale = max(width / image.width, height / image.height)
            w, h = round(image.width * scale), round(image.height * scale)
            check_size(w, h)
            layer = Layer(
                path.stem, image, width=w, height=h,
                x=(width - w) // 2, y=(height - h) // 2,
            )
            if self.confirm():
                self.suggested = Path.home() / "Pictures" / (path.stem + "-thumbnail.pattimage")
                self.sources.add(path)
                self.install_doc(Document((width, height), [layer]))
        except EDIT_ERRORS as exc:
            self.error(exc)

    def share_artwork(self):
        try:
            path = send_artwork(self.doc, (self.path or self.suggested).stem)
            self.statusBar().showMessage(
                f"Saved {path.name}  ·  In Studio, choose File → Import Pattimage Artwork…"
            )
            return path
        except EDIT_ERRORS as exc:
            self.error(exc)

    def import_shared(self):
        dialog = SharedImages(self, importing=True)
        if dialog.exec() and dialog.path():
            self.import_images([dialog.path()], fit=True)

    def import_images(self, paths=None, fit=False):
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
                    width, height = self.doc.size
                    scale = min(1, width / im.width, height / im.height) if fit else 1
                    w, h = max(1, round(im.width * scale)), max(1, round(im.height * scale))
                    self.doc.add(
                        Layer(
                            Path(path).stem,
                            im,
                            width=w if scale < 1 else 0,
                            height=h if scale < 1 else 0,
                            x=(width - w) // 2,
                            y=(height - h) // 2,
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
                    layer = self.doc.layer
                    box_w = layer.width or layer.image.width
                    box_h = layer.height or layer.image.height
                    image = read_image(name)
                    self.sources.add(Path(name).resolve())
                    # Fit the new picture inside the old box without
                    # stretching it, centered; position, mask, effects and
                    # the pixel scaling rule stay with the layer.
                    k = min(box_w / image.width, box_h / image.height)
                    w = max(1, round(image.width * k))
                    h = max(1, round(image.height * k))
                    self.change(
                        image=image,
                        width=w,
                        height=h,
                        x=layer.x + (box_w - w) // 2,
                        y=layer.y + (box_h - h) // 2,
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
        """YouTube list sizes (320 x 180 and 160 x 90) with a duration badge,
        the safe area and an optional B image side by side. Preview only."""
        dlg = Form(self, "Thumbnail preview")
        image = self.doc.render()
        other = {"image": None}
        badge = QCheckBox("Duration badge")
        badge.setChecked(True)
        duration = QLineEdit("12:34")
        duration.setMaxLength(8)
        safe = QCheckBox("Safe area")
        row = QHBoxLayout()
        for widget in (badge, duration, safe):
            row.addWidget(widget)
        compare = QPushButton("Compare with… (A/B)")
        row.addWidget(compare)
        dlg.form.addRow(row)
        grid = QGridLayout()
        dlg.form.addRow(grid)

        def draw():
            while grid.count():
                grid.takeAt(0).widget().deleteLater()
            images = [("A", image)] + ([("B", other["image"])] if other["image"] else [])
            for col, (name, picture) in enumerate(images):
                if len(images) > 1:
                    grid.addWidget(QLabel(name), 0, col)
                for r, w in enumerate((320, 160), start=1):
                    label = QLabel()
                    thumb = thumbnail_preview(
                        picture, w, duration.text() if badge.isChecked() else "",
                        safe.isChecked())
                    label.setPixmap(QPixmap.fromImage(qt(thumb)))
                    grid.addWidget(label, r, col)

        def pick():
            name, _ = QFileDialog.getOpenFileName(
                dlg, "Compare with", "",
                "Thumbnail (*.pattimage *.png *.jpg *.jpeg *.webp)")
            if name:
                try:
                    other["image"] = (
                        Document.load(name).render()
                        if name.lower().endswith(".pattimage") else read_image(name))
                    draw()
                except EDIT_ERRORS as exc:
                    self.error(exc)

        for signal in (badge.toggled, safe.toggled):
            signal.connect(lambda *_: draw())
        duration.editingFinished.connect(draw)
        compare.clicked.connect(pick)
        draw()
        self.preview_dialog = dlg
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
            estimate = dlg.add("File size", QLabel("…"))
            estimate.setWordWrap(True)
            picture = self.doc.render()
            timer = QTimer(dlg)
            timer.setSingleShot(True)
            timer.setInterval(250)

            def update_estimate():
                try:
                    sizes = export_sizes(picture, (w.value(), h.value()), quality.value(),
                                         bg.text(), trans.isChecked())
                except EDIT_ERRORS:
                    estimate.setText("—")
                    return
                text = "  ·  ".join(f"{k.replace('WEBP', 'WebP')} {human_size(v)}" for k, v in sizes.items())
                estimate.setText(text)

            timer.timeout.connect(update_estimate)
            for box in (w, h, quality):
                box.valueChanged.connect(lambda _v: timer.start())
            trans.toggled.connect(lambda _on: timer.start())
            update_estimate()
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
    if len(sys.argv) > 1 and sys.argv[1] == "--cut-out-job":
        # Patti'studio's "Cut out moving character": no window.
        sys.exit(video_cutout.run_job(sys.argv[2:]))
    from shared import desktop_identity

    desktop_identity("Pattimage")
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
    elif len(sys.argv) > 2 and sys.argv[1] == "--thumbnail-from":
        window.thumbnail_from(sys.argv[2])
    elif len(sys.argv) > 2 and sys.argv[1] == "--tool":
        # Patti Hub's quick links open a Pattimage tool directly.
        tools = {"template": window.builtin_template}
        if sys.argv[2] in tools:
            QTimer.singleShot(0, tools[sys.argv[2]])
    elif len(sys.argv) > 1:
        window.open(sys.argv[1])
    window.canvas.fit()
    shared.request_hub_check(window)
    sys.exit(app.exec())
