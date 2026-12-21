"""Patti Hub media converter, one active transfer with independent link analysis."""
import json
import os
import sys
from pathlib import Path

from PySide6.QtCore import Qt, QSettings, QSize, QStandardPaths, QThread, QUrl, Signal
from PySide6.QtGui import QColor, QDesktopServices, QIcon, QLinearGradient, QPainter, QPainterPath, QPixmap
from PySide6.QtNetwork import QNetworkAccessManager, QNetworkRequest
from PySide6.QtWidgets import (
    QApplication, QButtonGroup, QComboBox, QFileDialog, QFrame, QHBoxLayout,
    QHeaderView, QLabel, QLineEdit, QMessageBox, QProgressBar, QPushButton,
    QTableWidget, QTableWidgetItem, QVBoxLayout, QWidget,
)

import conversion
from shared import desktop_identity, glyph, launch, logo, request_hub_check, theme


class Worker(QThread):
    progress = Signal(str, int)

    def __init__(self, url, request=None):
        super().__init__()
        self.url, self.request = url, request
        self.error = self.result = None

    def check(self):
        if self.isInterruptionRequested():
            raise InterruptedError("Cancelled")

    def run(self):
        try:
            self.result = conversion.run(self.url, self.request, self.progress.emit, self.check)
        except Exception as exc:
            self.error = "Cancelled" if self.isInterruptionRequested() else str(exc)


class Header(QLabel):
    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        p.scale(self.width() / 1000, self.height() / 72)
        for offset, opacity in [(125, 60), (0, 235)]:
            arc = QPainterPath()
            arc.moveTo(270, 76)
            arc.cubicTo(800 + offset, 65, 630 + offset, -6, 845 + offset, -15)
            g = QLinearGradient(320, 0, 840 + offset, 0)
            for x, c in [(0,"#111115"), (.68,"#8d2700"), (.81,"#ff6800"), (.87,"#fff89d"), (1,"#5f1300")]:
                color = QColor(c)
                color.setAlpha(opacity)
                g.setColorAt(x, color)
            for width, alpha in [(45,.05),(24,.09),(9,.24),(2,1)]:
                from PySide6.QtGui import QPen
                p.setOpacity(alpha)
                p.setPen(QPen(g, width))
                p.drawPath(arc)
        p.end()
        super().paintEvent(event)


def button(text, action, icon="", name=""):
    b = QPushButton(("  " if icon and text else "") + text)
    b.setObjectName(name)
    if icon:
        b.setIcon(glyph(icon))
        b.setIconSize(QSize(19, 19))
    b.clicked.connect(action)
    return b


def row(layout):
    line = QHBoxLayout()
    line.setSpacing(10)
    layout.addLayout(line)
    return line


def open_path(path):
    if path.exists():
        QDesktopServices.openUrl(QUrl.fromLocalFile(str(path.resolve())))
    else:
        QMessageBox.information(None, "PattiConvertor", "The file or folder could not be found.")


class Converter(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("PattiConvertor")
        self.setWindowIcon(QIcon(logo("PattiConvertor")))
        self.resize(1180, 750)
        self.settings = QSettings("PattiCreative", "PattiConvertor")
        self.net = QNetworkAccessManager(self)
        self.analysis = self.worker = self.info = None
        self.jobs = []
        self.covers = {}
        self.paused = self.closing = False
        self.history = json.loads(self.settings.value("history", "[]"))
        layout = QHBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        rail = QFrame()
        rail.setObjectName("rail")
        rail.setFixedWidth(207)
        layout.addWidget(rail)
        menu = QVBoxLayout(rail)
        menu.setContentsMargins(12, 22, 12, 16)
        brand = row(menu)
        mark = QLabel()
        mark.setPixmap(logo("PattiConvertor").scaledToWidth(40, Qt.SmoothTransformation))
        brand.addWidget(mark)
        brand.addWidget(QLabel("<b style='font-size:17px'>PattiConvertor</b>"), 1)
        menu.addSpacing(18)
        self.nav = QButtonGroup(self)
        for i, (name, icon) in enumerate([("Convert","download"), ("Download Queue","list"),
                                          ("History","clock"), ("Settings","sliders-horizontal")]):
            b = button(name, lambda checked, n=i: self.page(n), icon, "nav")
            b.setCheckable(True)
            self.nav.addButton(b, i)
            menu.addWidget(b)
        menu.addStretch()
        menu.addWidget(button("Back to Patti Hub", lambda: launch(self, "PattiHub"), "exit", "nav"))
        main = QVBoxLayout()
        main.setContentsMargins(18, 0, 22, 18)
        main.setSpacing(12)
        layout.addLayout(main, 1)
        self.heading = Header()
        self.heading.setFixedHeight(66)
        self.heading.setStyleSheet("font-size:28px;font-weight:700")
        main.addWidget(self.heading)
        self.form = QWidget()
        main.addWidget(self.form)
        form = QVBoxLayout(self.form)
        form.setContentsMargins(0,0,0,0)
        form.setSpacing(14)
        link = row(form)
        self.url = QLineEdit()
        self.url.setPlaceholderText("Paste a YouTube link")
        self.url.setClearButtonEnabled(True)
        self.url.addAction(glyph("link"), QLineEdit.LeadingPosition)
        self.url.textChanged.connect(self.reset)
        self.url.returnPressed.connect(self.analyze)
        link.addWidget(self.url, 1)
        self.go = button("Analyze", self.analyze, name="primary")
        link.addWidget(self.go)
        card = QFrame()
        card.setObjectName("preview")
        form.addWidget(card)
        details = QHBoxLayout(card)
        details.setSpacing(18)
        self.thumb = QLabel()
        self.thumb.setFixedSize(176, 99)
        self.thumb.setAlignment(Qt.AlignCenter)
        details.addWidget(self.thumb)
        caption = QVBoxLayout()
        caption.addStretch()
        self.title = QLabel()
        self.title.setTextFormat(Qt.PlainText)
        self.title.setWordWrap(True)
        self.title.setMaximumHeight(54)
        self.title.setStyleSheet("font-size:18px;font-weight:650")
        caption.addWidget(self.title)
        self.meta = QLabel()
        self.meta.setTextFormat(Qt.PlainText)
        self.meta.setStyleSheet("color:#cac9ce")
        self.meta.setWordWrap(True)
        caption.addWidget(self.meta)
        caption.addStretch()
        details.addLayout(caption, 1)
        tabs = row(form)
        self.types = QButtonGroup(self)
        for i, (kind, icon) in enumerate([("MP4 Video","film"), ("MP3 Audio","audio-lines")]):
            b = button(kind, self.qualities, icon, "tab")
            b.setCheckable(True)
            self.types.addButton(b, i)
            tabs.addWidget(b)
        self.types.button(0).setChecked(True)
        tabs.addStretch()
        options = row(form)
        self.quality = QComboBox()
        self.quality.setMinimumWidth(140)
        self.quality.currentIndexChanged.connect(self.rate)
        self.fps = QLabel()
        default = Path(QStandardPaths.writableLocation(QStandardPaths.DownloadLocation)) / "PattiConvertor"
        self.folder = QLineEdit(self.settings.value("folder", str(default)))
        self.folder.setReadOnly(True)
        self.folder.addAction(glyph("folder"), QLineEdit.LeadingPosition)
        for label, field, stretch in [("Quality",self.quality,0), ("Source",self.fps,0), ("Output Folder",self.folder,1)]:
            col = QVBoxLayout()
            col.addWidget(QLabel(label))
            col.addWidget(field)
            options.addLayout(col, stretch)
        options.addWidget(button("Browse", self.browse), 0, Qt.AlignBottom)
        actions = row(form)
        self.download = button("Download", self.enqueue, "download", "primary")
        actions.addWidget(self.download)
        actions.addWidget(QLabel("Only download media you own or have permission to use."), 1)
        self.preferences = QWidget()
        prefs = QVBoxLayout(self.preferences)
        prefs.addWidget(QLabel("Default download folder"))
        self.location = QLabel(self.folder.text())
        self.location.setWordWrap(True)
        prefs.addWidget(self.location)
        prefs.addWidget(button("Change folder", self.browse, "folder"))
        prefs.addWidget(QLabel("History stores the last 50 completed downloads on this computer."))
        prefs.addWidget(button("Clear history (keep files)", self.clear_history, "trash"))
        prefs.addStretch()
        main.addWidget(self.preferences, 1)
        self.controls = QWidget()
        controls = QHBoxLayout(self.controls)
        controls.setContentsMargins(0,8,0,0)
        self.count = QLabel()
        self.count.setStyleSheet("font-size:18px;font-weight:600")
        controls.addWidget(self.count, 1)
        self.pause = button("Pause queue", self.toggle, "pause")
        self.pause.setToolTip("Let the active download finish before pausing")
        controls.addWidget(self.pause)
        controls.addWidget(button("Clear finished", self.clear, "trash"))
        main.addWidget(self.controls)
        self.table = QTableWidget(0, 6)
        self.table.setIconSize(QSize(70, 40))
        self.table.setHorizontalHeaderLabels(["Title","Format","Quality","Size","Status",""])
        self.table.verticalHeader().hide()
        self.table.setEditTriggers(QTableWidget.NoEditTriggers)
        self.table.setSelectionBehavior(QTableWidget.SelectRows)
        self.table.setShowGrid(False)
        self.table.horizontalHeader().setSectionResizeMode(0, QHeaderView.Stretch)
        for i, width in enumerate([80, 95, 96, 225, 68], 1):
            self.table.setColumnWidth(i, width)
        self.table.verticalHeader().setDefaultSectionSize(50)
        self.table.cellDoubleClicked.connect(self.open_item)
        main.addWidget(self.table, 1)
        self.reset()
        self.page(0)

    def page(self, n):
        self.nav.button(n).setChecked(True)
        self.heading.setText(["Convert media", "Download Queue", "History", "Settings"][n])
        self.form.setVisible(n == 0)
        self.preferences.setVisible(n == 3)
        self.controls.setVisible(n < 2)
        self.table.setVisible(n != 3)
        self.refresh()

    def reset(self):
        self.info = None
        self.thumb.setPixmap(logo("PattiConvertor").scaledToHeight(88, Qt.SmoothTransformation))
        self.title.setText("YouTube video")
        self.meta.setText("Analyze a video or Short to see its available qualities.")
        self.qualities()

    def analyze(self):
        if self.analysis:
            self.analysis.requestInterruption()
            return
        self.reset()
        try:
            url = conversion.canonical(self.url.text())
        except ValueError as e:
            self.meta.setText(str(e))
            return
        self.url.setEnabled(False)
        self.meta.setText("Checking available streams…")
        self.go.setText("Cancel")
        self.analysis = Worker(url)
        self.analysis.finished.connect(self.analyzed)
        self.analysis.start()

    def analyzed(self):
        job, self.analysis = self.analysis, None
        self.url.setEnabled(True)
        self.go.setText("Analyze")
        if self.closing:
            self.close()
            return
        if job.error or job.isInterruptionRequested():
            self.meta.setText((job.error or "Cancelled")[:220])
            return
        self.info = job.result
        title, seconds, sizes = self.info
        self.title.setText(title)
        self.title.setToolTip(title)
        self.meta.setText(f"YouTube   •   {seconds//60:02}:{seconds%60:02}   •   {len(sizes)} video qualities")
        self.types.button(0).setEnabled(bool(sizes))
        if not sizes:
            self.types.button(1).setChecked(True)
        self.qualities()
        req = QNetworkRequest(QUrl("https://i.ytimg.com/vi/" + job.url[-11:] + "/mqdefault.jpg"))
        req.setTransferTimeout(10000)
        reply = self.net.get(req)
        def thumbnail():
            pix = QPixmap()
            if pix.loadFromData(reply.readAll()):
                cover = pix.scaled(176, 99, Qt.KeepAspectRatio, Qt.SmoothTransformation)
                if self.info is job.result:
                    self.thumb.setPixmap(cover)
                self.covers[job.url] = QIcon(cover)
                if len(self.covers) > 50:
                    del self.covers[next(iter(self.covers))]
                for i, item in enumerate(self.items):
                    if item.get("url") == job.url:
                        self.table.item(i, 0).setIcon(self.covers[job.url])
            reply.deleteLater()
        reply.finished.connect(thumbnail)

    def qualities(self):
        self.quality.clear()
        audio = self.types.checkedId() == 1
        for q in ([320,256,192,128] if audio else self.info[2] if self.info else []):
            self.quality.addItem(str(q) + (" kbps" if audio else "p"), q)
        index = self.quality.findData(192 if audio else 1080)
        self.quality.setCurrentIndex(max(0,index))
        self.download.setEnabled(bool(self.info and self.quality.count()))
        self.rate()

    def rate(self):
        q = self.quality.currentData()
        fps = self.info[2].get(q) if self.info else None
        self.fps.setText("Audio" if self.types.checkedId() else f"{fps:g} FPS" if fps else "Original")

    def browse(self):
        path = QFileDialog.getExistingDirectory(self, "Output folder", self.folder.text())
        if path:
            self.folder.setText(str(Path(path)))
            self.location.setText(self.folder.text())
            self.settings.setValue("folder", self.folder.text())

    def clear_history(self):
        self.history.clear()
        self.settings.remove("history")

    def enqueue(self):
        self.jobs.append(dict(title=self.info[0], url=conversion.canonical(self.url.text()),
                              kind="mp3" if self.types.checkedId() else "mp4",
                              quality=self.quality.currentText(), q=self.quality.currentData(),
                              folder=self.folder.text(), status="Queued"))
        self.refresh()
        self.advance()

    def advance(self):
        if self.worker or self.paused or self.closing:
            return
        for item in self.jobs:
            if item["status"] == "Queued":
                self.active = item
                item["status"] = "Starting…"
                self.worker = Worker(item["url"], (Path(item["folder"]),item["kind"],item["q"]))
                self.worker.progress.connect(self.progress)
                self.worker.finished.connect(self.completed)
                self.refresh()
                self.worker.start()
                break

    def progress(self, text, percent):
        self.active.update(status=text, percent=percent)
        if self.nav.checkedId() < 2:
            self.status(self.jobs.index(self.active), self.active)

    def completed(self):
        worker, self.worker = self.worker, None
        item = self.active
        if worker.result:
            path = worker.result
            item.update(path=str(path), size=f"{path.stat().st_size / 1048576:.1f} MB" if path.exists() else "—", status="Completed")
            self.history = [{k:item[k] for k in ("title","kind","quality","path","size","status")}] + self.history[:49]
            self.settings.setValue("history", json.dumps(self.history))
        else:
            item.update(status=worker.error or "Failed")
        item["done"] = True
        self.refresh()
        if self.closing:
            self.close()
        else:
            self.advance()

    def toggle(self):
        self.paused = not self.paused
        self.pause.setText("  Resume queue" if self.paused else "  Pause queue")
        self.pause.setIcon(glyph("play" if self.paused else "pause"))
        self.advance()

    def clear(self):
        self.jobs = [j for j in self.jobs if not j.get("done")]
        self.refresh()

    def remove(self, item):
        if self.worker and self.active is item:
            self.worker.requestInterruption()
            item["status"] = "Cancelling…"
        else:
            self.jobs.remove(item)
        self.refresh()

    def open_item(self, index, column):
        item = self.items[index]
        if "path" in item:
            open_path(Path(item["path"]))
        elif item.get("done"):
            QMessageBox.information(self, "Download", item["status"])

    def status(self, i, item):
        bar = self.table.cellWidget(i, 4)
        if not bar:
            bar = QProgressBar()
            self.table.setCellWidget(i, 4, bar)
        pct = item.get("percent", -1) if not item.get("done") else -1
        bar.setValue(max(0, pct))
        bar.setFormat(item["status"] + (f"  {pct}%" if pct >= 0 else ""))
        bar.setToolTip(item.get("path", item["status"]))

    def refresh(self):
        self.count.setText(f"Download Queue ({len(self.jobs)})")
        self.items = self.history if self.nav.checkedId() == 2 else self.jobs
        self.table.setRowCount(0)
        self.table.setRowCount(len(self.items))
        for i, item in enumerate(self.items):
            for col, text in enumerate([item["title"],item["kind"].upper(),item["quality"],item.get("size","—")]):
                cell = QTableWidgetItem(text)
                if col == 0 and item.get("url") in self.covers:
                    cell.setIcon(self.covers[item["url"]])
                cell.setToolTip(text)
                self.table.setItem(i,col,cell)
            self.status(i,item)
            if "path" in item:
                b = button("", lambda checked, j=item: open_path(Path(j["path"]).parent), "folder")
                b.setToolTip("Show folder • Double-click the title to play")
            else:
                b = button("", lambda checked, j=item: self.remove(j), "x")
                b.setToolTip("Cancel or remove")
            self.table.setCellWidget(i,5,b)

    def closeEvent(self, event):
        if self.worker or self.analysis or (not self.closing and any(j["status"] == "Queued" for j in self.jobs)):
            if not self.closing and QMessageBox.question(self, "PattiConvertor", "Cancel pending work and close?") != QMessageBox.Yes:
                event.ignore()
                return
            self.closing = True
            self.setEnabled(False)
            for task in (self.worker, self.analysis):
                if task:
                    task.requestInterruption()
                    event.ignore()

        else:
            event.accept()


STYLE = theme("#ff8622") + """
QWidget {font: 10.5pt "Segoe UI"; background:#0e0f13;}
QLabel {background:transparent;}
QFrame#preview {background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #1d1d23,stop:1 #131419);border:1px solid #303238;border-radius:10px;}
QPushButton, QLineEdit, QComboBox {padding:8px 12px; min-height:20px;}
QPushButton#nav {background:transparent;border:1px solid transparent;text-align:left;padding:11px 9px;}
QPushButton#nav:hover {background:#252429;}
QPushButton#primary, QPushButton#nav:checked {border:1px solid #ff8c11;border-radius:8px;background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #ff7a00,stop:.26 #ac3400,stop:1 #481300);font-weight:600;padding:11px 18px;}
QPushButton#nav:checked {padding:11px 9px;}
QPushButton#primary:hover {background:#dc5204;}
QPushButton#primary:disabled {background:#292a2e;border-color:#36373d;color:#909095;}
QPushButton#tab {min-width:120px;}
QPushButton#tab:checked {background:#482311;border:1px solid #b05012;border-bottom:3px solid #ff9700;}
QLineEdit:focus {border:1px solid #ff8529;}
QHeaderView::section {background:#1b1c21;border:0;padding:8px;color:#ccc;}
QTableWidget {border:1px solid #28292e;background:#141519;selection-background-color:#492911;}
QTableWidget::item {padding:6px;border-bottom:1px solid #292a31;}
QProgressBar {margin:9px 3px;border:0;border-radius:5px;background:#1b1c22;font-size:12px;text-align:center;color:white;}
QProgressBar::chunk {background:#ac4409;border-radius:5px;}
"""


if __name__ == "__main__":
    desktop_identity("PattiConvertor")
    # A windowed Windows executable has no console for the extractor's diagnostics.
    if sys.stderr is None:
        sys.stderr = open(os.devnull, "w", encoding="utf8")
    if sys.stdout is None:
        sys.stdout = open(os.devnull, "w", encoding="utf8")
    app = QApplication(sys.argv)
    app.setStyle("Fusion")
    app.setStyleSheet(STYLE)
    window = Converter()
    if "--test-online" in sys.argv:
        # Explicit, optional packaging check. Never runs at install or startup.
        import tempfile
        import subprocess
        import traceback
        def report_failure(kind, error, tb):
            with open(Path(tempfile.gettempdir()) / "PattiConvertor-online-test.log", "w", encoding="utf8") as log:
                traceback.print_exception(kind, error, tb, file=log)
                while error:
                    for cause in getattr(error, "unexpected_errors", []):
                        traceback.print_exception(cause, file=log)
                    error = error.__cause__ or error.__context__
        def online_check(directory):
            url = "https://youtu.be/aqz-KE-bpKQ"
            ff = conversion.tools()[1]
            for kind, q in (("mp4", 144), ("mp3", 128)):
                path = conversion.run(url, (Path(directory), kind, q), lambda *_: None, lambda: None)
                data = subprocess.check_output([ff / "ffprobe.exe", "-v", "error", "-of", "json",
                    "-show_entries", "stream=codec_type,codec_name,height,bit_rate", path],
                    creationflags=subprocess.CREATE_NO_WINDOW)
                streams = {s["codec_type"]: s for s in json.loads(data)["streams"]}
                if kind == "mp4":
                    assert streams["video"]["height"] == q and "audio" in streams
                else:
                    assert streams["audio"]["codec_name"] == "mp3" and int(streams["audio"]["bit_rate"]) == q * 1000
        try:
            with tempfile.TemporaryDirectory() as directory:
                online_check(directory)
        except Exception:
            report_failure(*sys.exc_info())
            sys.exit(1)
        sys.exit(0)
    if "--self-test" in sys.argv:
        import ssl
        ssl.create_default_context()
        import yt_dlp_ejs
        assert conversion.tools()[0].is_file()
        with conversion.YoutubeDL({"quiet": True}) as dl:
            assert dl.get_info_extractor("Youtube")
        window.types.button(1).click()
        assert window.quality.currentData() == 192
        sys.exit(0)
    window.show()
    request_hub_check(window)
    sys.exit(app.exec())
