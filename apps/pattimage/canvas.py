import cv2
import numpy as np
from PIL import Image, ImageDraw
from PySide6.QtCore import QPointF, QRectF, Qt, QTimer
from PySide6.QtGui import QBrush, QColor, QImage, QPainter, QPainterPath, QPen, QPixmap
from PySide6.QtWidgets import (
    QGraphicsPixmapItem,
    QGraphicsScene,
    QGraphicsView,
    QListWidget,
    QStyledItemDelegate,
)
from shared import glyph

from .brush import Stroke
from .engine import qt, wand

PAINT_TOOLS = ("Brush", "Eraser", "Mask brush", "Retouch", "Clone", "Healing")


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
        self.adjust_brush = None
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
        # Photoshop-style painting: the stroke shows while the mouse moves.
        self.stroke = None
        self.stroke_item = None
        self.last_paint = None
        self.cursor_at = None
        self.paint_timer = QTimer(self)
        self.paint_timer.setSingleShot(True)
        self.paint_timer.timeout.connect(self.show_stroke)

    def show_image(self, image):
        self.points = []
        self.scene().clear()
        self.bounds = QRectF(0, 0, *image.size)
        self.stroke = None
        self.stroke_item = None
        # A wide pasteboard round the image, as in Photoshop, so zooming can
        # keep the point under the mouse in place.
        m = max(image.size)
        self.scene().setSceneRect(self.bounds.adjusted(-m, -m, m, m))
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
        self.fitInView(self.bounds.adjusted(-25, -25, 25, 25), Qt.KeepAspectRatio)
        self.centerOn(self.bounds.center())
        self.editor.status()

    def wheelEvent(self, event):
        self.zoom(1.15 if event.angleDelta().y() > 0 else 1 / 1.15,
                  event.position().toPoint())

    def zoom(self, factor, at=None):
        """Zoom by factor, keeping the image point under `at` (a viewport
        position, the mouse for the wheel) where it is."""
        if not 0.02 <= self.transform().m11() * factor <= 40:
            return
        if at is None:
            at = self.viewport().rect().center()
        before = self.mapToScene(at)
        self.auto_fit = False
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAsNeeded)
        self.setVerticalScrollBarPolicy(Qt.ScrollBarAsNeeded)
        anchor = self.transformationAnchor()
        self.setTransformationAnchor(QGraphicsView.NoAnchor)
        self.scale(factor, factor)
        self.setTransformationAnchor(anchor)
        moved = self.mapToScene(at) - before
        h, v = self.horizontalScrollBar(), self.verticalScrollBar()
        scale = self.transform().m11()
        h.setValue(h.value() - round(moved.x() * scale))
        v.setValue(v.value() - round(moved.y() * scale))
        self.editor.status()

    def keyPressEvent(self, e):
        if e.key() in (Qt.Key_BracketLeft, Qt.Key_BracketRight) and self.tool in PAINT_TOOLS:
            # Photoshop: [ and ] change the size, with Shift the hardness.
            up = e.key() == Qt.Key_BracketRight
            if e.modifiers() & Qt.ShiftModifier:
                box = self.editor.soft
                box.setValue(box.value() + (25 if up else -25))
            else:
                box = self.editor.brush
                v = box.value()
                step = 1 if v < 10 else 5 if v < 50 else 10 if v < 100 else 25 if v < 300 else 50
                box.setValue(v + (step if up else -step))
            self.viewport().update()
        elif e.key() == Qt.Key_Space:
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
        if self.tool in PAINT_TOOLS and self.cursor_at is not None and not self.space:
            r = self.editor.brush.value() / 2
            if self.adjust_brush is not None:
                inner = r * self.editor.soft.value() / 100
                p.save()
                p.setBrush(QColor(255, 50, 50, 65))
                p.setPen(QPen(QColor("#ff6868"), 0))
                p.drawEllipse(self.cursor_at, r, r)
                p.drawEllipse(self.cursor_at, inner, inner)
                p.restore()
            for color, width in ((QColor(0, 0, 0, 160), 3), (QColor(255, 255, 255, 230), 1)):
                pen = QPen(color, width)
                pen.setCosmetic(True)
                p.setPen(pen)
                p.drawEllipse(self.cursor_at, r, r)
            p.setPen(QPen(QColor("#20c76a"), 0))
        source = self.editor.clone_point()
        if self.tool == "Clone" and source is not None:
            r = 7 / self.transform().m11()
            for color, width in ((QColor(0, 0, 0, 170), 3), (QColor(255, 255, 255, 235), 1)):
                pen = QPen(color, width)
                pen.setCosmetic(True)
                p.setPen(pen)
                p.drawLine(QPointF(source[0] - r, source[1]), QPointF(source[0] + r, source[1]))
                p.drawLine(QPointF(source[0], source[1] - r), QPointF(source[0], source[1] + r))
            p.setPen(QPen(QColor("#20c76a"), 0))
        if self.points and self.tool not in PAINT_TOOLS:
            a = QPointF(*self.points[0])
            b = QPointF(*self.points[-1])
            box = QRectF(a, b).normalized()
            if self.tool in ("Lasso", "Polygon"):
                path = QPainterPath(a)
                for pt in self.points[1:]:
                    path.lineTo(*pt)
                p.drawPath(path)
            elif self.tool == "Ellipse":
                p.drawEllipse(box)
            elif self.tool == "Gradient":
                p.drawLine(a, b)
                r = 4 / self.transform().m11()
                p.drawEllipse(a, r, r)
            else:
                p.drawRect(box)

    def mousePressEvent(self, e):
        self.setFocus()
        if self.space or self.tool == "Hand" or e.button() == Qt.MiddleButton:
            self.pan = e.position().toPoint()
            return
        if (self.tool in PAINT_TOOLS and e.modifiers() & Qt.AltModifier
                and (e.button() == Qt.RightButton or
                     (e.button() == Qt.LeftButton and self.tool != "Clone"))):
            self.adjust_brush = (e.position(), self.editor.brush.value(), self.editor.soft.value())
            self.cursor_at = self.mapToScene(e.position().toPoint())
            self.viewport().update()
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
        elif self.tool == "Bucket":
            if 0 <= pos[0] < doc.size[0] and 0 <= pos[1] < doc.size[1]:
                editor.bucket(pos)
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
        elif self.tool == "Clone" and e.modifiers() & Qt.AltModifier:
            editor.set_clone_source(self.scene_xy(e))  # Alt-click: where to copy from
        elif self.tool in PAINT_TOOLS:
            if self.tool == "Clone":
                if editor.clone_source is None:
                    editor.statusBar().showMessage("Alt-click where to copy from first", 4000)
                    return
                editor.start_clone(self.scene_xy(e))
            self.begin_stroke(self.scene_xy(e), e.modifiers() & Qt.ShiftModifier)
        elif self.tool != "Move":
            self.points = [pos]
        self.viewport().update()

    def scene_xy(self, event):
        p = self.mapToScene(event.position().toPoint())
        return p.x(), p.y()

    def begin_stroke(self, pos, straight=False):
        ed = self.editor
        self.stroke = Stroke(ed.doc.size, ed.brush.value(), ed.soft.value(), ed.strength.value())
        if straight and self.last_paint is not None:
            # Shift-click: a straight line from the end of the last stroke.
            self.stroke.to(*self.last_paint)
        self.stroke.to(*pos)
        self.paint_timer.start(0)

    def show_stroke(self):
        """Shows the stroke so far over the image, in the paint colour (the
        eraser shows the see-through checkerboard, the mask brush red)."""
        stroke = self.stroke
        if stroke is None or stroke.box is None:
            return
        left, top, right, bottom = stroke.box
        alpha = stroke.mask[top:bottom, left:right] * (255 * stroke.opacity)
        h, w = alpha.shape
        if self.tool == "Eraser":
            color = (58, 58, 63)
        elif self.tool == "Mask brush":
            color = (255, 40, 60)
            alpha = alpha * 0.55
        elif self.tool in ("Retouch", "Clone", "Healing"):
            color = (235, 235, 240)
            alpha = alpha * 0.35
        else:
            c = QColor(self.editor.ink.text())
            color = (c.red(), c.green(), c.blue())
        rgba = np.empty((h, w, 4), "uint8")
        rgba[..., :3] = color
        rgba[..., 3] = np.round(alpha).astype("uint8")
        image = QImage(rgba.data, w, h, 4 * w, QImage.Format_RGBA8888).copy()
        if self.stroke_item is None:
            self.stroke_item = QGraphicsPixmapItem()
            self.stroke_item.setZValue(10)
            self.scene().addItem(self.stroke_item)
        self.stroke_item.setPixmap(QPixmap.fromImage(image))
        self.stroke_item.setPos(left, top)

    def end_stroke(self):
        stroke = self.stroke
        self.stroke = None
        self.paint_timer.stop()
        if self.stroke_item is not None:
            self.scene().removeItem(self.stroke_item)
            self.stroke_item = None
        if stroke is None or stroke.box is None:
            return
        self.last_paint = stroke.last
        self.editor.paint(stroke.image(), self.tool, ready=True)

    def leaveEvent(self, e):
        self.cursor_at = None
        self.viewport().update()
        super().leaveEvent(e)

    def focusOutEvent(self, event):
        self.adjust_brush = None
        super().focusOutEvent(event)

    def mouseMoveEvent(self, e):
        if self.adjust_brush is not None:
            origin, size, hardness = self.adjust_brush
            delta = e.position() - origin
            ed = self.editor
            ed.brush.setValue(round(size + delta.x() / max(.1, self.transform().m11())))
            ed.soft.setValue(round(hardness - delta.y() / 2))
            ed.statusBar().showMessage(f"Size {ed.brush.value()} px    Hardness {ed.soft.value()}%")
            self.viewport().update()
            return
        if self.tool in PAINT_TOOLS:
            self.cursor_at = self.mapToScene(e.position().toPoint())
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
        elif self.stroke is not None:
            self.stroke.to(*self.scene_xy(e))
            if not self.paint_timer.isActive():
                self.paint_timer.start(0)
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
        if self.adjust_brush is not None:
            self.adjust_brush = None
            self.cursor_at = self.mapToScene(e.position().toPoint())
            self.viewport().update()
            self.editor.status()
            return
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
        elif self.stroke is not None:
            self.stroke.to(*self.scene_xy(e))
            self.end_stroke()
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
                self.editor.run(lambda: doc.crop(box), "Crop")
            return
        if self.tool == "Shape":
            self.editor.shape(box)
            return
        if self.tool == "Gradient":
            if pts[0] != pts[-1]:
                self.editor.fill_gradient(pts[0], pts[-1])
            return
        mask = Image.new("L", doc.size)
        draw = ImageDraw.Draw(mask)
        if self.tool in ("Lasso", "Polygon"):
            if len(pts) < 3:
                return
            draw.polygon(pts, fill=255)
        elif self.tool == "Ellipse":
            draw.ellipse(box, fill=255)
        else:
            draw.rectangle(box, fill=255)
        self.editor.select(mask, self.mode)
