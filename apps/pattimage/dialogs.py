from pathlib import Path
from typing import ClassVar

from PySide6.QtCore import QPoint, QRect, Qt, QTimer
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
        self.body.selectAll()

    def values(self):
        text = self.body.toPlainText()
        if not text.strip() or len(text) > 5000:
            raise ValueError("Use between 1 and 5000 characters.")
        return {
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
