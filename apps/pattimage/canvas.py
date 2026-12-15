import cv2
import numpy as np
from PIL import Image, ImageDraw
from PySide6.QtCore import QPointF, QRectF, Qt, QTimer
from PySide6.QtGui import QBrush, QColor, QPainter, QPainterPath, QPen, QPixmap
from PySide6.QtWidgets import (
    QGraphicsScene,
    QGraphicsView,
    QListWidget,
    QStyledItemDelegate,
)
from shared import glyph

from .engine import qt, wand


def mode_for(event, default):
    shift = bool(event.modifiers() & Qt.ShiftModifier)
    alt = bool(event.modifiers() & Qt.AltModifier)
    return (
        "Intersect"
        if shift and alt
        else "Add"
        if shift
        else "Subtract"
        if alt
        else default
    )


class VisibilityDelegate(QStyledItemDelegate):
    def paint(self, painter, option, index):
        super().paint(painter, option, index)
        visible = index.data(Qt.CheckStateRole) == Qt.Checked.value
        rect = option.rect
        glyph(
            "eye" if visible else "eye-off", "#f2f5f4" if visible else "#999fa9"
        ).paint(painter, rect.left() + 6, rect.center().y() - 8, 17, 17)


class Layers(QListWidget):
    def __init__(self):
        super().__init__()
        self.setItemDelegate(VisibilityDelegate(self))
        self.setStyleSheet(
            "QListWidget::indicator {width:18px;height:18px;image:none;"
            "background:transparent;border:none;}"
        )

    def mousePressEvent(self, event):
        item = self.itemAt(event.position().toPoint())
        if (
            item
            and event.button() == Qt.LeftButton
            and event.modifiers() & Qt.ControlModifier
        ):
            self.window().alpha(
                self.count() - 1 - self.row(item), mode_for(event, "New")
            )
            return
        super().mousePressEvent(event)


class Canvas(QGraphicsView):
    def __init__(self, editor):
        super().__init__(editor)
        self.editor = editor
        self.grid = False
        self.auto_fit = True
        self.fit_timer = QTimer(self)
        self.fit_timer.setSingleShot(True)
        self.fit_timer.timeout.connect(self.refit)
        self.setScene(QGraphicsScene(self))
        self.setTransformationAnchor(QGraphicsView.AnchorUnderMouse)
        self.setBackgroundBrush(QColor("#101012"))
        self.setRenderHint(QPainter.SmoothPixmapTransform)
        self.points = []
        self.pan = None
        self.space = False
        self.moving = None
        self.handle = None
        self.tool = "Move"
        self.setMouseTracking(True)
        tile = QPixmap(24, 24)
        tile.fill(QColor("#414146"))
        with QPainter(tile) as painter:
            painter.fillRect(0, 0, 12, 12, QColor("#333338"))
            painter.fillRect(12, 12, 12, 12, QColor("#333338"))
        self.checker = QBrush(tile)
        self.marquee = QPainterPath()

    def show_image(self, image):
        self.points = []
        self.scene().clear()
        self.bounds = QRectF(0, 0, *image.size)
        self.scene().setSceneRect(self.bounds.adjusted(-25, -25, 25, 25))
        self.scene().addRect(self.bounds, QPen(Qt.NoPen), self.checker)
        self.scene().addPixmap(QPixmap.fromImage(qt(image)))
        mask = self.editor.doc.selection
        self.marquee = QPainterPath()
        if mask is not None:
            contours, _ = cv2.findContours(
                (np.asarray(mask) > 0).astype("uint8"),
                cv2.RETR_LIST,
                cv2.CHAIN_APPROX_SIMPLE,
            )
            for contour in contours:
                self.marquee.moveTo(*map(int, contour[0, 0]))
                for p in contour[1:]:
                    self.marquee.lineTo(*map(int, p[0]))
                self.marquee.closeSubpath()
        self.viewport().update()

    def toggle_grid(self):
        self.grid = not self.grid
        self.viewport().update()

    def actual(self):
        self.auto_fit = False
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAsNeeded)
        self.setVerticalScrollBarPolicy(Qt.ScrollBarAsNeeded)
        self.resetTransform()
        self.editor.status()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self, "fit_timer") and self.auto_fit:
            self.fit_timer.start(0)

    def refit(self):
        if self.auto_fit and hasattr(self, "bounds"):
            self.fit()

    def fit(self):
        self.auto_fit = True
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.setVerticalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.fitInView(self.sceneRect(), Qt.KeepAspectRatio)
        self.editor.status()

    def wheelEvent(self, event):
        self.zoom(1.15 if event.angleDelta().y() > 0 else 1 / 1.15)

    def zoom(self, factor):
        if 0.02 <= self.transform().m11() * factor <= 40:
            self.auto_fit = False
            self.setHorizontalScrollBarPolicy(Qt.ScrollBarAsNeeded)
            self.setVerticalScrollBarPolicy(Qt.ScrollBarAsNeeded)
            self.scale(factor, factor)
            self.editor.status()

    def keyPressEvent(self, e):
        if e.key() == Qt.Key_Space:
            self.space = True
        elif e.key() == Qt.Key_Escape:
            self.points = []
            self.viewport().update()
        else:
            super().keyPressEvent(e)

    def keyReleaseEvent(self, e):
        if e.key() == Qt.Key_Space:
            self.space = False
        super().keyReleaseEvent(e)

    def xy(self, event):
        p = self.mapToScene(event.position().toPoint())
        return round(p.x()), round(p.y())

    def layer_rect(self):
        layer = self.editor.doc.layer
        w, h = layer.source().size
        return QRectF(layer.x, layer.y, layer.width or w, layer.height or h)

    def drawForeground(self, p, rect):
        if self.grid and hasattr(self, "bounds"):
            p.save()
            p.setClipRect(self.bounds)
            p.setPen(QPen(QColor(255, 255, 255, 68), 0))
            w, h = self.editor.doc.size
            step = 64
            while step * self.transform().m11() < 16:
                step *= 2
            for x in range(0, w, step):
                p.drawLine(x, 0, x, h)
            for y in range(0, h, step):
                p.drawLine(0, y, w, y)
            p.restore()
        p.setPen(QPen(Qt.white, 0))
        p.drawPath(self.marquee)
        p.setPen(QPen(Qt.black, 0, Qt.DashLine))
        p.drawPath(self.marquee)
        p.setPen(QPen(QColor("#20c76a"), 0))
        if self.editor.doc.layer and self.tool == "Move":
            bounds = self.layer_rect()
            if self.handle:
                bounds = self.handle
            p.drawRect(bounds)
            r = 5 / self.transform().m11()
            p.drawEllipse(bounds.bottomRight(), r, r)
        if self.points:
            a = QPointF(*self.points[0])
            b = QPointF(*self.points[-1])
            box = QRectF(a, b).normalized()
            if self.tool in ("Lasso", "Polygon", "Brush", "Eraser", "Mask brush"):
                path = QPainterPath(a)
                for pt in self.points[1:]:
                    path.lineTo(*pt)
                p.drawPath(path)
            elif self.tool == "Ellipse":
                p.drawEllipse(box)
            else:
                p.drawRect(box)

    def mousePressEvent(self, e):
        self.setFocus()
        if self.space or self.tool == "Hand" or e.button() == Qt.MiddleButton:
            self.pan = e.position().toPoint()
            return
        if e.button() != Qt.LeftButton:
            return
        editor = self.editor
        doc = editor.doc
        pos = self.xy(e)
        self.mode = mode_for(e, editor.mode.currentText())
        if self.tool == "Polygon":
            self.points.append(pos)
        elif self.tool == "Select":
            for row, layer in enumerate(reversed(doc.layers)):
                if layer.visible and layer.opacity:
                    image, (left, top) = layer.render(False)
                    x, y = pos[0] - left, pos[1] - top
                    if (
                        0 <= x < image.width
                        and 0 <= y < image.height
                        and image.getpixel((x, y))[3]
                    ):
                        editor.list.setCurrentRow(row)
                        break
        elif self.tool == "Move" and doc.layer and not doc.layer.locked:
            self.moving = pos
            self.initial = self.layer_rect()
            self.resize_layer = (
                self.initial.bottomRight() - QPointF(*pos)
            ).manhattanLength() * self.transform().m11() < 16
        elif self.tool == "Text":
            editor.text(pos=pos)
        elif self.tool == "Zoom":
            self.zoom(1.25)
        elif self.tool in ("Wand", "Picker"):
            if 0 <= pos[0] < doc.size[0] and 0 <= pos[1] < doc.size[1]:
                if self.tool == "Picker":
                    editor.set_color(
                        "#{:02x}{:02x}{:02x}".format(*doc.render().getpixel(pos)[:3])
                    )
                elif doc.layer:
                    editor.select(
                        wand(
                            doc.layer.on_canvas(doc.size),
                            pos,
                            editor.tolerance.value(),
                            editor.contiguous.isChecked(),
                        ),
                        self.mode,
                    )
        elif self.tool != "Move":
            self.points = [pos]
        self.viewport().update()

    def mouseMoveEvent(self, e):
        if self.pan is not None:
            delta = e.position().toPoint() - self.pan
            self.pan = e.position().toPoint()
            for bar, n in [
                (self.horizontalScrollBar(), delta.x()),
                (self.verticalScrollBar(), delta.y()),
            ]:
                bar.setValue(bar.value() - n)
        elif self.moving:
            pos = self.xy(e)
            dx, dy = pos[0] - self.moving[0], pos[1] - self.moving[1]
            self.handle = QRectF(self.initial)
            if self.resize_layer:
                self.handle.setWidth(max(1, self.initial.width() + dx))
                height = self.initial.height() + dy
                if self.editor.link.isChecked():
                    height = (
                        self.initial.height()
                        * self.handle.width()
                        / self.initial.width()
                    )
                self.handle.setHeight(max(1, height))
            else:
                self.handle.translate(dx, dy)
        elif self.points and self.tool != "Polygon":
            self.points.append(self.xy(e))
        self.viewport().update()

    def mouseDoubleClickEvent(self, e):
        if self.tool == "Polygon" and len(self.points) >= 3:
            self.finish()
        elif (
            self.tool == "Move" and self.editor.doc.layer and self.editor.doc.layer.text
        ):
            self.editor.text(self.editor.doc.layer)

    def mouseReleaseEvent(self, e):
        if self.pan is not None:
            self.pan = None
            return
        if self.moving:
            self.moving = None
            box = self.handle
            self.handle = None
            if box:
                self.editor.change(
                    x=round(box.x()),
                    y=round(box.y()),
                    width=max(1, round(box.width())),
                    height=max(1, round(box.height())),
                )
        elif self.points and self.tool != "Polygon":
            self.points.append(self.xy(e))
            self.finish()

    def finish(self):
        pts = self.points
        self.points = []
        doc = self.editor.doc
        x, y = pts[0]
        u, v = pts[-1]
        box = (min(x, u), min(y, v), max(x, u) + 1, max(y, v) + 1)
        if self.tool == "Crop":
            box = (
                max(0, box[0]),
                max(0, box[1]),
                min(doc.size[0], box[2]),
                min(doc.size[1], box[3]),
            )
            if box[2] - box[0] > 1 and box[3] - box[1] > 1:
                self.editor.run(lambda: doc.crop(box))
            return
        if self.tool == "Shape":
            self.editor.shape(box)
            return
        mask = Image.new("L", doc.size)
        draw = ImageDraw.Draw(mask)
        if self.tool in ("Brush", "Eraser", "Mask brush"):
            width = self.editor.brush.value()
            draw.line(pts, fill=255, width=width, joint="curve")
            for a, b in (pts[0], pts[-1]):
                r = width // 2
                draw.ellipse((a - r, b - r, a + r, b + r), fill=255)
            self.editor.paint(mask, self.tool)
            return
        if self.tool in ("Lasso", "Polygon"):
            if len(pts) < 3:
                return
            draw.polygon(pts, fill=255)
        elif self.tool == "Ellipse":
            draw.ellipse(box, fill=255)
        else:
            draw.rectangle(box, fill=255)
        self.editor.select(mask, self.mode)
