from pathlib import Path
from typing import ClassVar

from PySide6.QtCore import QPoint, QRect, QSignalBlocker, Qt, QTimer
from PySide6.QtGui import (
    QFont,
    QFontDatabase,
    QFontInfo,
    QImage,
    QPainter,
    QPen,
    QPixmap,
)
from PySide6.QtWidgets import (
    QCheckBox,
    QDialog,
    QDialogButtonBox,
    QDoubleSpinBox,
    QFileDialog,
    QFontComboBox,
    QFormLayout,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QListWidget,
    QListWidgetItem,
    QMenu,
    QMessageBox,
    QPlainTextEdit,
    QPushButton,
    QTableWidget,
    QTableWidgetItem,
    QVBoxLayout,
    QWidget,
)
from shared import PRESETS, button, choices, color_button, number

from .amplify import Event, format_time, parse_time, suggest_times
from .animated_fx import (
    FIRE_PALETTES,
    FRAME_COLORS,
    STINGER_STYLES,
    electric_frames,
    fire_frames,
    logo_stinger,
    neon_frames,
)
from .engine import (
    GLOW_PRESETS,
    MODES,
    STYLES,
    check_size,
    complete_effect,
    effect_kind,
    effect_order,
    format_word_colors,
    glow_preset,
    new_effect,
    new_effect_key,
    parse_word_colors,
)
from .generators import Row


class Form(QDialog):
    def __init__(self, parent, title):
        super().__init__(parent)
        self.setWindowTitle(title)
        self.setMinimumWidth(375)
        self.main = QVBoxLayout(self)
        self.form = QFormLayout()
        self.main.addLayout(self.form)
        buttons = QDialogButtonBox(QDialogButtonBox.Ok | QDialogButtonBox.Cancel)
        buttons.accepted.connect(self.accept)
        buttons.rejected.connect(self.reject)
        self.main.addWidget(buttons)

    def add(self, label, widget):
        self.form.addRow(label, widget)
        return widget


class New(Form):
    def __init__(self, parent, preset):
        super().__init__(parent, "New image project")
        self.name = self.add("Name", QLineEdit("Untitled"))
        self.preset = self.add("Preset", choices([*PRESETS, "Custom"], preset))
        self.w = self.add("Width", number(1280, 1, 16384))
        self.h = self.add("Height", number(720, 1, 16384))
        self.preset.currentTextChanged.connect(self.dimensions)
        self.dimensions(self.preset.currentText())
        self.bg = self.add(
            "Background", choices(["Transparent", "White", "Black", "Custom"])
        )
        self.color = self.add("Custom color", color_button("#222632"))
        self.folder = self.add("Folder", QLineEdit(str(Path.home() / "Pictures")))
        self.add("", button("Choose folder…", self.choose))

    def choose(self):
        path = QFileDialog.getExistingDirectory(
            self, "Project folder", self.folder.text()
        )
        if path:
            self.folder.setText(path)

    def dimensions(self, key):
        if key in PRESETS:
            w, h = PRESETS[key]
            self.w.setValue(w)
            self.h.setValue(h)

    def accept(self):
        try:
            check_size(self.w.value(), self.h.value())
            name = self.name.text().strip()
            if (
                not name
                or Path(name).name != name
                or any(s in name for s in '<>:"/\\|?*')
            ):
                raise ValueError("Choose a valid file name.")
        except ValueError as exc:
            QMessageBox.warning(self, "New project", str(exc))
            return
        super().accept()


class Text(Form):
    def __init__(self, parent, layer):
        super().__init__(parent, "Editable text")
        self.body = self.add("Title", QPlainTextEdit(layer.text))
        self.body.setMaximumHeight(110)
        self.family = self.add("Family", QFontComboBox())
        self.family.setCurrentFont(QFont(layer.font))
        self.size = self.add("Size", number(layer.size, 1, 1000))
        self.color = self.add("Color", color_button(layer.color))
        self.bold = self.add("Bold", QCheckBox())
        self.bold.setChecked(layer.bold)
        self.italic = self.add("Italic", QCheckBox())
        self.italic.setChecked(layer.italic)
        self.align = self.add(
            "Alignment", choices(["Left", "Center", "Right"], layer.align)
        )
        self.spacing = self.add("Letter spacing", number(layer.spacing, 0, 200))
        self.leading = self.add("Line spacing", number(layer.leading, 0, 200))
        self.fit = self.add("Max width (0 = none)", number(layer.fit_width, 0, 16384))
        self.fit.setToolTip("Long text gets a smaller font instead of being cut")
        self.words = self.add("Word colors", QLineEdit(format_word_colors(layer.word_colors)))
        self.words.setPlaceholderText("BUFF=#24ed93, NERF=#ef443a")
        self.words.setToolTip("Words drawn in their own color (case does not matter)")
        self.perspective = self.add("Perspective %", number(layer.perspective, -80, 80))
        self.perspective.setToolTip("Shrinks the right edge (negative: the left) so the text leans away")
        self.tilt = self.add("Tilt %", number(layer.tilt, -80, 80))
        self.tilt.setToolTip("Narrows the top (negative: the bottom), like text lying on the floor")
        if layer.font not in QFontDatabase.families():
            note = QLabel(
                f"The font \u201c{layer.font}\u201d is not installed: the text shows in "
                f"{QFontInfo(QFont(layer.font)).family()}. Install it or pick another family."
            )
            note.setWordWrap(True)
            note.setStyleSheet("color:#ffc047")
            self.form.insertRow(0, note)
        self.glow_controls = {}
        self.original_effects = layer.effects
        self.original_enabled = layer.enabled
        glow_row = QHBoxLayout()
        self.form.addRow("Glow", glow_row)
        for kind in ("Inner Glow", "Outer Glow"):
            control = QCheckBox(kind)
            glow_row.addWidget(control)
            control.setChecked(any(effect_kind(key) == kind and fx.get("on", True)
                                   for key, fx in layer.effects.items()))
            control.setToolTip("Set color, spread and size in Properties > Effects")
            self.glow_controls[kind] = (control, control.isChecked())
        self.body.selectAll()

    def values(self):
        text = self.body.toPlainText()
        if not text.strip() or len(text) > 5000:
            raise ValueError("Use between 1 and 5000 characters.")
        effects = dict(self.original_effects)
        for kind, (control, initial) in self.glow_controls.items():
            if control.isChecked() == initial:
                continue
            keys = [k for k in effects if effect_kind(k) == kind]
            if not keys:
                effects[kind] = new_effect(kind)
            for key in keys:
                effects[key] = dict(effects[key], on=control.isChecked())
        return {
            "effects": effects,
            "enabled": self.original_enabled or effects != self.original_effects,
            "text": text,
            "name": text.splitlines()[0][:48],
            "font": self.family.currentFont().family(),
            "size": self.size.value(),
            "color": self.color.text(),
            "bold": self.bold.isChecked(),
            "italic": self.italic.isChecked(),
            "align": self.align.currentText(),
            "fit_width": self.fit.value(),
            "word_colors": parse_word_colors(self.words.text()),
            "perspective": self.perspective.value(),
            "tilt": self.tilt.value(),
            "spacing": self.spacing.value(),
            "leading": self.leading.value(),
        }


class Styles(Form):
    """Layer Style editor. A layer can hold several effects of one kind (for
    example a tight strong glow and a wide soft one); each can be switched off,
    duplicated, removed and moved. The list order is the drawing order."""

    MENUS: ClassVar[dict] = {
        "blend": MODES,
        "position": ["Outside", "Inside", "Center"],
        "source": ["Edge", "Center"],
        "type": ["Linear", "Radial"],
    }
    LIMITS: ClassVar[dict] = {
        "size": (1, 128),
        "angle": (0, 360),
        "scale": (1, 300),
        "midpoint": (1, 99),
        "distance": (0, 300),
        "spread": (0, 64),
        "choke": (0, 64),
        "intensity": (0, 360),
        "softness": (0, 100),
        "depth": (0, 300),
    }

    def __init__(self, parent, effects, preview, ordered=False, canvas_height=720):
        super().__init__(parent, "Layer Style")
        self.preview = preview
        self.canvas_height = canvas_height
        self.timer = QTimer(self)
        self.timer.setSingleShot(True)
        self.timer.timeout.connect(self.show_preview)
        self.names = QListWidget()
        self.names.setFixedWidth(185)
        self.names.currentRowChanged.connect(self.show_page)
        self.names.itemChanged.connect(self.item_toggled)
        self.page = QWidget()
        self.page_form = QFormLayout(self.page)
        row = QHBoxLayout()
        row.addWidget(self.names)
        row.addWidget(self.page, 1)
        self.form.addRow(row)
        add = QPushButton("Add effect")
        menu = QMenu(add)
        for kind in STYLES:
            menu.addAction(kind, lambda k=kind: self.add_effect(k))
        menu.addSeparator()
        glow = menu.addMenu("Glow presets")
        for preset in GLOW_PRESETS:
            glow.addAction(preset, lambda p=preset: self.add_effect(
                "Outer Glow", glow_preset(p, self.canvas_height)))
        add.setMenu(menu)
        tools = QHBoxLayout()
        tools.addWidget(add)
        for label, fn in (
            ("Duplicate", self.duplicate),
            ("Delete", self.delete),
            ("Up", lambda: self.move(-1)),
            ("Down", lambda: self.move(1)),
            ("Clear all", self.clear_all),
        ):
            tools.addWidget(button(label, fn))
        self.form.addRow(tools)
        self.resize(620, 480)
        self.items = [
            [key, complete_effect(effect_kind(key), effects[key])]
            for key in effect_order(effects, ordered)
        ]
        self.rebuild(0)

    # The list ------------------------------------------------------------
    def rebuild(self, row):
        self.names.blockSignals(True)
        self.names.clear()
        for key, fx in self.items:
            item = QListWidgetItem(key)
            item.setFlags(item.flags() | Qt.ItemIsUserCheckable)
            item.setCheckState(Qt.Checked if fx.get("on", True) else Qt.Unchecked)
            self.names.addItem(item)
        self.names.blockSignals(False)
        if self.items:
            self.names.setCurrentRow(max(0, min(row, len(self.items) - 1)))
        self.show_page(self.names.currentRow())

    def item_toggled(self, item):
        row = self.names.row(item)
        if 0 <= row < len(self.items):
            fx = self.items[row][1]
            if item.checkState() == Qt.Checked:
                fx.pop("on", None)
            else:
                fx["on"] = False
            self.timer.start(50)

    def add_effect(self, kind, fx=None):
        keys = {k: None for k, _ in self.items}
        self.items.append([new_effect_key(keys, kind), dict(fx or new_effect(kind))])
        self.rebuild(len(self.items) - 1)
        self.timer.start(50)

    def duplicate(self):
        row = self.names.currentRow()
        if 0 <= row < len(self.items):
            keys = {k: None for k, _ in self.items}
            key, fx = self.items[row]
            self.items.insert(row + 1, [new_effect_key(keys, effect_kind(key)), dict(fx)])
            self.rebuild(row + 1)
            self.timer.start(50)

    def delete(self):
        row = self.names.currentRow()
        if 0 <= row < len(self.items):
            del self.items[row]
            self.rebuild(row)
            self.timer.start(50)

    def move(self, step):
        row = self.names.currentRow()
        to = row + step
        if 0 <= row < len(self.items) and 0 <= to < len(self.items):
            self.items[row], self.items[to] = self.items[to], self.items[row]
            self.rebuild(to)
            self.timer.start(50)

    def clear_all(self):
        self.items = []
        self.rebuild(0)
        self.timer.start(50)

    # The settings of the selected effect ----------------------------------
    def show_page(self, row):
        while self.page_form.rowCount():
            self.page_form.removeRow(0)
        if not 0 <= row < len(self.items):
            return
        fx = self.items[row][1]
        for name, value in fx.items():
            if name == "on":
                continue

            if name in self.MENUS:
                widget = choices(self.MENUS[name], value)
                widget.currentTextChanged.connect(
                    lambda v, k=name, f=fx: self.set_value(f, k, v))
            elif name in ("color", "end"):
                holder = []
                widget = color_button(
                    value,
                    lambda k=name, f=fx, h=holder: self.set_value(f, k, h[0].text()),
                )
                holder.append(widget)
            else:
                widget = number(value, *self.LIMITS.get(name, (0, 100)))
                widget.valueChanged.connect(
                    lambda v, k=name, f=fx: self.set_value(f, k, v))
            label = {"end": "Far color", "intensity": "Intensity %",
                     "softness": "Softness %", "amount": "Amount %",
                     "depth": "Depth %", "center_x": "Center X %",
                     "center_y": "Center Y %"}.get(name, name.title())
            if effect_kind(self.items[row][0]) == "Bevel & Emboss":
                label = {"color": "Highlight", "end": "Shadow"}.get(name, label)
            self.page_form.addRow(label, widget)

    def set_value(self, fx, key, value):
        if fx.get(key) != value:
            fx[key] = value
            self.timer.start(50)

    def show_preview(self):
        self.preview(self.values())

    def values(self):
        return {key: dict(fx) for key, fx in self.items}

    def done(self, result):
        self.timer.stop()
        super().done(result)


class BuffNerf(Form):
    """Rows of skill changes for the Buff & Nerf generator."""

    COLUMNS = ("Skill", "Old", "New", "Unit", "Lower is better", "Icon file")

    def __init__(self, parent):
        super().__init__(parent, "Buff & Nerf")
        self.resize(760, 420)
        self.title = self.add("Title", QLineEdit("BUFF & NERF"))
        self.subtitle = self.add("Subtitle", QLineEdit("UPDATE"))
        self.table = QTableWidget(0, len(self.COLUMNS))
        self.table.setHorizontalHeaderLabels(self.COLUMNS)
        self.table.horizontalHeader().setStretchLastSection(True)
        self.form.addRow(self.table)
        tools = QHBoxLayout()
        tools.addWidget(button("Add skill", lambda: self.add_row()))
        tools.addWidget(button("Remove", self.remove_row))
        tools.addWidget(button("Icon…", self.pick_icon))
        self.form.addRow(tools)
        for row in (("Cooldown", 12, 10, "s", True), ("Damage", 100, 120, "", False)):
            self.add_row(*row)

    def add_row(self, skill="Skill", old=0, new=0, unit="", lower=False, icon=""):
        r = self.table.rowCount()
        self.table.insertRow(r)
        self.table.setItem(r, 0, QTableWidgetItem(skill))
        for col, value in ((1, old), (2, new)):
            box = QDoubleSpinBox()
            box.setRange(-1e9, 1e9)
            box.setDecimals(2)
            box.setValue(value)
            self.table.setCellWidget(r, col, box)
        self.table.setItem(r, 3, QTableWidgetItem(unit))
        check = QCheckBox()
        check.setChecked(lower)
        check.setToolTip("For values where less is better, such as a cooldown")
        self.table.setCellWidget(r, 4, check)
        self.table.setItem(r, 5, QTableWidgetItem(icon))

    def remove_row(self):
        if self.table.currentRow() >= 0:
            self.table.removeRow(self.table.currentRow())

    def pick_icon(self):
        r = self.table.currentRow()
        if r >= 0:
            name, _ = QFileDialog.getOpenFileName(
                self, "Skill icon", "", "Images (*.png *.jpg *.jpeg *.webp *.bmp)")
            if name:
                self.table.setItem(r, 5, QTableWidgetItem(name))

    def rows(self):
        out = []
        for r in range(self.table.rowCount()):
            def text(col, r=r):
                item = self.table.item(r, col)
                return item.text().strip() if item else ""
            out.append(Row(
                text(0) or f"Skill {r + 1}",
                self.table.cellWidget(r, 1).value(),
                self.table.cellWidget(r, 2).value(),
                text(3),
                self.table.cellWidget(r, 4).isChecked(),
                text(5),
            ))
        if not out:
            raise ValueError("Add at least one skill.")
        return out


class BoxPicker(Form):
    """Drag a box around the character on the video's first frame."""

    def __init__(self, parent, frame_bgr):
        super().__init__(parent, "Cut out a moving character")
        h, w = frame_bgr.shape[:2]
        self.scale = min(1.0, 900 / w, 520 / h)
        rgb = frame_bgr[..., ::-1].copy()
        image = QImage(rgb.data, w, h, w * 3, QImage.Format_RGB888).copy()
        self.pixmap = QPixmap.fromImage(image).scaled(
            round(w * self.scale), round(h * self.scale), Qt.KeepAspectRatio,
            Qt.SmoothTransformation)
        self.view = QLabel()
        self.view.setPixmap(self.pixmap)
        self.view.setCursor(Qt.CrossCursor)
        self.form.addRow(QLabel("Drag a box around the character (with its weapon)."))
        self.form.addRow(self.view)
        from .video_cutout import AURAS

        self.aura = self.add("Aura", choices(AURAS))
        self.frame = frame_bgr
        self.form.addRow(button("Check the cut on this frame", self.check_cut))
        self.start = None
        self.rect = QRect()
        self.view.mousePressEvent = self._press
        self.view.mouseMoveEvent = self._move
        self.view.mouseReleaseEvent = self._move

    def _point(self, event):
        p = event.position().toPoint()
        return QPoint(max(0, min(p.x(), self.pixmap.width() - 1)),
                      max(0, min(p.y(), self.pixmap.height() - 1)))

    def _press(self, event):
        self.start = self._point(event)
        self.rect = QRect(self.start, self.start)

    def _move(self, event):
        if self.start is None:
            return
        self.rect = QRect(self.start, self._point(event)).normalized()
        shown = self.pixmap.copy()
        with QPainter(shown) as p:
            p.setPen(QPen(Qt.green, 2, Qt.DashLine))
            p.drawRect(self.rect)
        self.view.setPixmap(shown)

    def check_cut(self):
        """Shows what will be kept on the first frame (the rest goes dark and
        checkered), before the whole clip is processed."""
        import numpy as np

        from .video_cutout import _grabcut

        try:
            x, y, w, h = self.box()
        except ValueError as exc:
            QMessageBox.information(self, "Cut out", str(exc))
            return None
        mx, my = round(w * 0.15), round(h * 0.1)
        mask = _grabcut(self.frame, (x - mx, y - my, w + 2 * mx, h + 2 * my))
        fh, fw = mask.shape
        yy, xx = np.mgrid[0:fh, 0:fw]
        checker = np.where(((yy // 12 + xx // 12) % 2)[..., None] == 0, 70, 40).astype(np.float32)
        keep = (mask.astype(np.float32) / 255)[..., None]
        shown = (self.frame.astype(np.float32) * keep + checker * (1 - keep)).astype(np.uint8)
        rgb = shown[..., ::-1].copy()
        image = QImage(rgb.data, fw, fh, fw * 3, QImage.Format_RGB888).copy()
        self.view.setPixmap(QPixmap.fromImage(image).scaled(
            self.pixmap.width(), self.pixmap.height(), Qt.KeepAspectRatio, Qt.SmoothTransformation))
        return mask

    def set_box(self, x, y, w, h):
        """Box in video pixels (for tests and keyboard users)."""
        k = self.scale
        self.rect = QRect(round(x * k), round(y * k), round(w * k), round(h * k))

    def box(self):
        if self.rect.width() < 8 or self.rect.height() < 8:
            raise ValueError("Drag a box around the character first.")
        k = self.scale
        r = self.rect
        return (round(r.x() / k), round(r.y() / k), round(r.width() / k), round(r.height() / k))


class Bracket(Form):
    """Players and results for the tournament bracket generator."""

    def __init__(self, parent):
        super().__init__(parent, "Tournament bracket")
        self.title = self.add("Title", QLineEdit("TOURNAMENT"))
        self.best_of = self.add("Best of", choices(["3", "5"], "3"))
        self.players = self.add("Players (one per line, 2 to 8)", QPlainTextEdit(
            "PLAYER 1\nPLAYER 2\nPLAYER 3\nPLAYER 4"))
        self.scores = self.add("Scores (one per match, in play order)", QPlainTextEdit(""))
        self.scores.setPlaceholderText("2-1\n0-2\n\n(empty = not played yet)")
        for box in (self.players, self.scores):
            box.setMaximumHeight(150)

    def values(self):
        players = [p for p in self.players.toPlainText().splitlines() if p.strip()]
        scores = self.scores.toPlainText().splitlines()
        return players, scores, int(self.best_of.currentText()), self.title.text().strip()


class Amplification(Form):
    """Events for the Amplification counter overlay."""

    COLUMNS = ("Time (m:ss)", "Success", "Gold", "Signs", "Level after (empty = auto)")

    def __init__(self, parent):
        super().__init__(parent, "Amplification Counter")
        self.resize(720, 440)
        self.start = self.add("Start level", number(0, 0, 20))
        self.video = self.add("Video size", choices(["1920 x 1080", "1280 x 720", "2560 x 1440"]))
        self.fps = self.add("Frame rate", choices(["30", "60"], "60"))
        self.corner = self.add("Corner", choices(["top-left", "top-right", "bottom-left",
                                                  "bottom-right"]))
        self.table = QTableWidget(0, len(self.COLUMNS))
        self.table.setHorizontalHeaderLabels(self.COLUMNS)
        self.table.horizontalHeader().setStretchLastSection(True)
        self.form.addRow(self.table)
        tools = QHBoxLayout()
        tools.addWidget(button("Add event", lambda: self.add_event()))
        tools.addWidget(button("Remove", lambda: self.table.removeRow(self.table.currentRow())))
        suggest = button("Suggest from video…", self.suggest)
        suggest.setToolTip("Finds sudden flashes in a recording (on this computer) and adds "
                           "them as events to check: set Success, Gold and Signs yourself")
        tools.addWidget(suggest)
        self.form.addRow(tools)

    def suggest(self, path=None):
        if path is None:
            path, _ = QFileDialog.getOpenFileName(
                self, "Recording", "", "Videos (*.mp4 *.mkv *.mov *.avi *.webm)")
        if not path:
            return 0
        try:
            times = suggest_times(path)
        except ValueError as exc:
            QMessageBox.warning(self, "Suggest from video", str(exc))
            return 0
        known = {self.table.item(r, 0).text() for r in range(self.table.rowCount())
                 if self.table.item(r, 0)}
        added = 0
        for t in times:
            text = format_time(t)
            if text not in known:
                self.add_event(text)
                added += 1
        QMessageBox.information(
            self, "Suggest from video",
            f"Added {added} moments to check." if added else "No sudden flashes were found.")
        return added

    def add_event(self, time="0:00", success=True, gold=0, signs=0, level=""):
        r = self.table.rowCount()
        self.table.insertRow(r)
        self.table.setItem(r, 0, QTableWidgetItem(time))
        check = QCheckBox()
        check.setChecked(success)
        self.table.setCellWidget(r, 1, check)
        for col, value in ((2, gold), (3, signs)):
            self.table.setCellWidget(r, col, number(value, 0, 1_000_000_000))
        self.table.setItem(r, 4, QTableWidgetItem(str(level)))

    def events(self):
        out = []
        for r in range(self.table.rowCount()):
            item = self.table.item(r, 0)
            level = self.table.item(r, 4)
            level = level.text().strip() if level else ""
            out.append(Event(
                parse_time(item.text() if item else "0"),
                self.table.cellWidget(r, 1).isChecked(),
                self.table.cellWidget(r, 2).value(),
                self.table.cellWidget(r, 3).value(),
                int(level) if level else None,
            ))
        if not out:
            raise ValueError("Add at least one event.")
        return out

    def video_size(self):
        w, h = self.video.currentText().split(" x ")
        return int(w), int(h)


def _preview_pixmap(image, box=(420, 236), background=(34, 36, 46)):
    """A frame with transparency shown on a dark card, scaled to fit `box`."""
    from PIL import Image

    image = image.copy()
    image.thumbnail(box)
    card = Image.new("RGBA", image.size, (*background, 255))
    card.alpha_composite(image)
    data = card.convert("RGB").tobytes()
    qimage = QImage(data, card.width, card.height, card.width * 3, QImage.Format_RGB888).copy()
    return QPixmap.fromImage(qimage)


def _note(text):
    label = QLabel(text)
    label.setWordWrap(True)
    return label


class _Player:
    """Plays a short list of preview pixmaps in a QLabel, over and over."""

    def __init__(self, label, interval=90):
        self.label = label
        self.pixmaps = []
        self.index = 0
        self.timer = QTimer(label)
        self.timer.setInterval(interval)
        self.timer.timeout.connect(self.step)

    def play(self, pixmaps):
        self.pixmaps = list(pixmaps)
        self.index = 0
        self.step()
        if len(self.pixmaps) > 1:
            self.timer.start()

    def step(self):
        if self.pixmaps:
            self.label.setPixmap(self.pixmaps[self.index % len(self.pixmaps)])
            self.index += 1


class AnimatedFrame(Form):
    """Electric or fire frame around a picture, as a looping clip."""

    EFFECTS = ("Electric", "Fire", "Neon chase")

    def __init__(self, parent, picture):
        super().__init__(parent, "Animated frame")
        self.picture = picture
        self.effect = self.add("Effect", choices(self.EFFECTS))
        self.color = self.add("Color", choices(FRAME_COLORS))
        self.strength = self.add("Strength", QDoubleSpinBox())
        self.strength.setRange(0.5, 2.0)
        self.strength.setSingleStep(0.1)
        self.strength.setValue(1.0)
        self.seconds = self.add("Loop length (seconds)", number(2, 1, 6))
        self.fps = self.add("Frame rate", choices(["25", "30", "60"], "30"))
        self.view = QLabel()
        self.view.setMinimumHeight(240)
        self.view.setAlignment(Qt.AlignCenter)
        self.form.addRow(self.view)
        self.form.addRow(button("Preview", self.preview))
        self.effect.currentTextChanged.connect(self._colors)
        self.color.currentTextChanged.connect(lambda _text: self.preview())
        self.strength.valueChanged.connect(lambda _value: self.preview())
        self.form.addRow(_note("The clip loops and keeps transparency: put it on a track "
                               "above your video in Patti'studio."))
        self.preview()

    def _colors(self, effect):
        names = FIRE_PALETTES if effect == "Fire" else FRAME_COLORS
        with QSignalBlocker(self.color):
            self.color.clear()
            self.color.addItems(list(names))
        self.preview()

    def frames(self, picture=None, frames=None):
        picture = picture or self.picture
        total = frames or int(self.seconds.value() * int(self.fps.currentText()))
        if self.effect.currentText() == "Fire":
            return fire_frames(picture, total, self.color.currentText(), self.strength.value()), total
        if self.effect.currentText() == "Neon chase":
            return neon_frames(picture, total, self.color.currentText(), self.strength.value()), total
        return electric_frames(picture, total, self.color.currentText(), self.strength.value()), total

    def preview(self):
        small = self.picture.copy()
        small.thumbnail((260, 260))
        frames, _ = self.frames(small, 12)
        if not hasattr(self, "player"):
            self.player = _Player(self.view)
        self.player.play(_preview_pixmap(frame) for frame in frames)


class LogoAnimation(Form):
    """Logo stinger for cuts, or a corner watermark."""

    SIZES: ClassVar[dict] = {"1920 x 1080": (1920, 1080), "1280 x 720": (1280, 720),
                            "2560 x 1440": (2560, 1440), "1080 x 1920 (vertical)": (1080, 1920)}

    def __init__(self, parent, logo_path=""):
        super().__init__(parent, "Logo animation")
        row = QHBoxLayout()
        self.path = QLineEdit(str(logo_path or ""))
        row.addWidget(self.path)
        row.addWidget(button("Browse…", self.browse))
        self.form.addRow("Logo", row)
        self.style = self.add("Style", choices(STINGER_STYLES))
        self.cover = self.add("", QCheckBox("Cover the cut (a panel fills the picture in the middle)"))
        self.cover.setChecked(True)
        self.color = self.add("Accent", choices(FRAME_COLORS, "Empatti Green"))
        self.size = self.add("Video size", choices(self.SIZES))
        self.fps = self.add("Frame rate", choices(["25", "30", "60"], "30"))
        self.seconds = self.add("Length (seconds)", QDoubleSpinBox())
        self.seconds.setRange(0.6, 4.0)
        self.seconds.setSingleStep(0.1)
        self.seconds.setValue(1.4)
        self.view = QLabel()
        self.view.setMinimumHeight(240)
        self.view.setAlignment(Qt.AlignCenter)
        self.form.addRow(self.view)
        for box in (self.style, self.color, self.size):
            box.currentTextChanged.connect(lambda _text: self.preview())
        self.cover.toggled.connect(lambda _on: self.preview())
        self.form.addRow(button("Preview", self.preview))
        self.form.addRow(_note("Put the clip on a track above the cut in Patti'studio: the "
                               "panel hides the cut while the logo passes."))
        if self.path.text():
            self.preview()

    def browse(self):
        path, _ = QFileDialog.getOpenFileName(self, "Logo", self.path.text() or str(Path.home()),
                                              "Images (*.png *.jpg *.jpeg *.webp)")
        if path:
            self.path.setText(path)
            self.preview()

    def logo(self):
        from PIL import Image

        path = Path(self.path.text().strip())
        if not path.is_file():
            raise ValueError("Choose your logo first (PNG works best).")
        return Image.open(path)

    def frames(self, size=None, fps=None):
        size = size or self.SIZES[self.size.currentText()]
        fps = fps or int(self.fps.currentText())
        total = max(2, round(self.seconds.value() * fps))
        return logo_stinger(self.logo(), self.style.currentText(), size, fps, self.seconds.value(),
                            self.cover.isChecked(), self.color.currentText()), total

    def preview(self):
        try:
            w, h = self.SIZES[self.size.currentText()]
            k = 420 / max(w, h)
            frames, _total = self.frames((round(w * k), round(h * k)), 10)
        except (OSError, ValueError):
            return
        if not hasattr(self, "player"):
            self.player = _Player(self.view, round(1000 / 10))
        self.player.play(_preview_pixmap(frame) for frame in frames)


class TemplateGallery(Form):
    """Pick a template by its picture."""

    def __init__(self, parent, folder):
        super().__init__(parent, "New from Empatti template")
        from PySide6.QtCore import QSize
        from PySide6.QtGui import QIcon
        from PySide6.QtWidgets import QListView

        self.resize(900, 620)
        self.list = QListWidget()
        self.list.setViewMode(QListView.IconMode)
        self.list.setIconSize(QSize(256, 144))
        self.list.setGridSize(QSize(276, 184))
        self.list.setResizeMode(QListView.Adjust)
        self.list.setMovement(QListView.Static)
        self.list.setWordWrap(True)
        for path in sorted(Path(folder).glob("*.pattimage")):
            item = QListWidgetItem(path.stem)
            item.setData(Qt.UserRole, str(path))
            picture = path.with_suffix(".jpg")
            if picture.is_file():
                item.setIcon(QIcon(str(picture)))
            self.list.addItem(item)
        if self.list.count():
            self.list.setCurrentRow(0)
        self.list.itemDoubleClicked.connect(lambda _item: self.accept())
        self.form.addRow(self.list)

    def path(self):
        item = self.list.currentItem()
        return Path(item.data(Qt.UserRole)) if item else None
