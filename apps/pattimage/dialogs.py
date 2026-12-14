from pathlib import Path

from PySide6.QtCore import QTimer
from PySide6.QtGui import QFont
from PySide6.QtWidgets import (
    QCheckBox,
    QDialog,
    QDialogButtonBox,
    QFileDialog,
    QFontComboBox,
    QFormLayout,
    QHBoxLayout,
    QLineEdit,
    QListWidget,
    QMessageBox,
    QPlainTextEdit,
    QStackedWidget,
    QVBoxLayout,
    QWidget,
)
from shared import PRESETS, button, choices, color_button, number

from .engine import MODES, STYLES, check_size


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
            "spacing": self.spacing.value(),
            "leading": self.leading.value(),
        }


class Styles(Form):
    def __init__(self, parent, effects, preview):
        super().__init__(parent, "Layer Style")
        self.preview = preview
        self.timer = QTimer(self)
        self.timer.setSingleShot(True)
        self.timer.timeout.connect(self.show_preview)
        self.tabs = QStackedWidget()
        self.names = QListWidget()
        self.names.setFixedWidth(165)
        self.names.currentRowChanged.connect(self.tabs.setCurrentIndex)
        row = QHBoxLayout()
        row.addWidget(self.names)
        row.addWidget(self.tabs)
        self.form.addRow(row)
        self.resize(530, 465)
        self.controls = {}
        self.build(effects)
        self.form.addRow(button("Reset styles", self.reset))

    def reset(self):
        self.build({})
        self.show_preview()

    def show_preview(self):
        self.preview(self.values())

    def build(self, effects):
        self.names.clear()
        while self.tabs.count():
            self.tabs.widget(0).deleteLater()
            self.tabs.removeWidget(self.tabs.widget(0))
        menus = {
            "blend": MODES,
            "position": ["Outside", "Inside", "Center"],
            "source": ["Edge", "Center"],
            "type": ["Linear", "Radial"],
        }
        limits = {
            "size": (1, 128),
            "angle": (0, 360),
            "scale": (1, 300),
            "midpoint": (1, 99),
            "distance": (0, 300),
            "spread": (0, 64),
            "choke": (0, 64),
        }
        for name, defaults in STYLES.items():
            page = QWidget()
            self.tabs.addWidget(page)
            self.names.addItem(name)
            item = self.names.item(self.names.count() - 1)
            item.setText(("✓  " if name in effects else "    ") + name)
            form = QFormLayout(page)
            enabled = QCheckBox(name)
            enabled.setChecked(name in effects)
            form.addRow(enabled)
            fields = {}
            self.controls[name] = (enabled, fields)
            enabled.toggled.connect(lambda: self.timer.start(50))
            enabled.toggled.connect(
                lambda on, i=item, n=name: i.setText(("✓  " if on else "    ") + n)
            )
            for key, value in effects.get(name, defaults).items():

                def change(*_, box=enabled):
                    box.setChecked(True)
                    self.timer.start(50)

                if key in menus:
                    widget = choices(menus[key], value)
                    widget.currentTextChanged.connect(change)
                elif key in ("color", "end"):
                    widget = color_button(value, change)
                else:
                    widget = number(value, *limits.get(key, (0, 100)))
                    widget.valueChanged.connect(change)
                form.addRow(key.title(), widget)
                fields[key] = widget
        self.names.setCurrentRow(
            list(STYLES).index(next(iter(effects))) if effects else 0
        )

    def values(self):
        result = {}
        for name, (enabled, fields) in self.controls.items():
            if enabled.isChecked():
                result[name] = {
                    k: (
                        v.value()
                        if hasattr(v, "value")
                        else v.currentText()
                        if hasattr(v, "currentText")
                        else v.text()
                    )
                    for k, v in fields.items()
                }
        return result

    def done(self, result):
        self.timer.stop()
        super().done(result)
