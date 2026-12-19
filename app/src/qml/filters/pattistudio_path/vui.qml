/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Gaming Toolkit: draw and edit the Animated Path route on the player.
 * Points mode: click to add a point at the end, drag a point to move it,
 * right-click (or double-click) a point to delete it, Ctrl+click on the
 * route to insert a point there. Freehand mode: drag to draw; the stroke is
 * smoothed and turned into editable points when the mouse is released.
 * Points are stored normalized (0..1), before the filter's Position /
 * Scale / Rotation, so the handles follow the transform at the playhead.
 */
import QtQuick
import Shotcut.Controls as Shotcut

Shotcut.VuiBase {
    id: vui

    property real zoom: (video.zoom > 0) ? video.zoom : 1
    property int handleSize: Math.max(Math.round(16 / zoom), 8)
    property var pts: []
    property var stroke: []
    property bool drawing: false

    function getPosition() {
        return Math.max(producer.position - (filter.in - producer.in), 0);
    }

    function load() {
        var text = filter.get('points');
        var list = [];
        if (text) {
            var pairs = text.split(';');
            for (var i = 0; i < pairs.length; i++) {
                var xy = pairs[i].split(',');
                if (xy.length === 2 && !isNaN(parseFloat(xy[0])) && !isNaN(parseFloat(xy[1])))
                    list.push(Qt.point(parseFloat(xy[0]), parseFloat(xy[1])));
            }
        }
        pts = list;
        canvas.requestPaint();
    }

    function save(list) {
        var parts = [];
        for (var i = 0; i < list.length; i++)
            parts.push(list[i].x.toFixed(5) + ',' + list[i].y.toFixed(5));
        filter.set('points', parts.join(';'));
    }

    // The filter's transform at the playhead (same maths as pathgeometry.cpp).
    function xf() {
        var pos = getPosition();
        return {
            "ox": filter.getDouble('offset_x', pos),
            "oy": filter.getDouble('offset_y', pos),
            "s": Math.max(0.01, filter.get('scale') === '' ? 1 : filter.getDouble('scale', pos)),
            "a": filter.getDouble('rotation', pos) * Math.PI / 180
        };
    }

    // Normalized point -> item pixels (after the transform).
    function toView(p, t) {
        var w = videoItem.width, h = videoItem.height;
        var vx = (p.x * w - w / 2) * t.s, vy = (p.y * h - h / 2) * t.s;
        var c = Math.cos(t.a), s = Math.sin(t.a);
        return Qt.point(w / 2 + vx * c - vy * s + t.ox * w, h / 2 + vx * s + vy * c + t.oy * h);
    }

    // Item pixels -> normalized point (before the transform).
    function fromView(x, y, t) {
        var w = videoItem.width, h = videoItem.height;
        var dx = x - w / 2 - t.ox * w, dy = y - h / 2 - t.oy * h;
        var c = Math.cos(-t.a), s = Math.sin(-t.a);
        var rx = (dx * c - dy * s) / t.s, ry = (dx * s + dy * c) / t.s;
        return Qt.point((rx + w / 2) / w, (ry + h / 2) / h);
    }

    function segmentDistance(p, a, b) {
        var abx = b.x - a.x, aby = b.y - a.y;
        var len2 = abx * abx + aby * aby;
        var t = len2 > 0 ? ((p.x - a.x) * abx + (p.y - a.y) * aby) / len2 : 0;
        t = Math.max(0, Math.min(1, t));
        var qx = a.x + abx * t, qy = a.y + aby * t;
        return Math.hypot(p.x - qx, p.y - qy);
    }

    // Moving average then Ramer-Douglas-Peucker (as PattiPath::simplify).
    function simplify(list, smoothing, tolerance) {
        if (list.length < 3)
            return list;
        var radius = Math.round(Math.max(0, Math.min(1, smoothing)) * 6);
        var smooth = list.slice();
        if (radius > 0) {
            for (var i = 1; i < list.length - 1; i++) {
                var sx = 0, sy = 0, n = 0;
                for (var k = i - radius; k <= i + radius; k++) {
                    if (k < 0 || k >= list.length)
                        continue;
                    sx += list[k].x;
                    sy += list[k].y;
                    n++;
                }
                smooth[i] = Qt.point(sx / n, sy / n);
            }
        }
        var keep = new Array(smooth.length).fill(false);
        keep[0] = keep[smooth.length - 1] = true;
        var stack = [[0, smooth.length - 1]];
        while (stack.length) {
            var range = stack.pop();
            var worst = -1, index = -1;
            for (var j = range[0] + 1; j < range[1]; j++) {
                var d = segmentDistance(smooth[j], smooth[range[0]], smooth[range[1]]);
                if (d > worst) {
                    worst = d;
                    index = j;
                }
            }
            if (worst > tolerance && index > 0) {
                keep[index] = true;
                stack.push([range[0], index]);
                stack.push([index, range[1]]);
            }
        }
        var out = [];
        for (var m = 0; m < smooth.length; m++)
            if (keep[m])
                out.push(smooth[m]);
        return out;
    }

    function smoothing() {
        var v = filter.get('pattistudio:smoothing');
        return v === '' ? 0.5 : filter.getDouble('pattistudio:smoothing') / 100;
    }

    Component.onCompleted: {
        load();
        application.showStatusMessage(filter.get('pattistudio:draw') === 'freehand' ? qsTr('Drag on the player to draw the route.') : qsTr('Click on the player to add route points. Drag a point to move it; right-click it to delete it.'));
    }

    Item {
        anchors.fill: parent
        clip: true

        Item {
            id: videoItem

            x: video.rect.x - video.offset.x
            y: video.rect.y - video.offset.y
            width: video.rect.width
            height: video.rect.height
            scale: zoom

            Canvas {
                id: canvas

                anchors.fill: parent
                onPaint: {
                    var ctx = getContext('2d');
                    ctx.reset();
                    var t = xf();
                    ctx.lineWidth = Math.max(1, 1.5 / zoom);
                    ctx.setLineDash([4, 4]);
                    ctx.strokeStyle = 'rgba(255,255,255,0.8)';
                    ctx.beginPath();
                    for (var i = 0; i < pts.length; i++) {
                        var v = toView(pts[i], t);
                        if (i === 0)
                            ctx.moveTo(v.x, v.y);
                        else
                            ctx.lineTo(v.x, v.y);
                    }
                    ctx.stroke();
                    if (stroke.length > 1) {
                        ctx.setLineDash([]);
                        ctx.strokeStyle = 'rgba(255,60,70,0.9)';
                        ctx.lineWidth = Math.max(2, 3 / zoom);
                        ctx.beginPath();
                        ctx.moveTo(stroke[0].x, stroke[0].y);
                        for (var k = 1; k < stroke.length; k++)
                            ctx.lineTo(stroke[k].x, stroke[k].y);
                        ctx.stroke();
                    }
                }
            }

            MouseArea {
                id: surface

                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                hoverEnabled: false
                cursorShape: Qt.CrossCursor
                onPressed: mouse => {
                    if (filter.get('pattistudio:draw') === 'freehand') {
                        drawing = true;
                        stroke = [Qt.point(mouse.x, mouse.y)];
                    }
                }
                onPositionChanged: mouse => {
                    if (drawing) {
                        var s = stroke;
                        s.push(Qt.point(mouse.x, mouse.y));
                        stroke = s;
                        canvas.requestPaint();
                    }
                }
                onReleased: mouse => {
                    if (!drawing)
                        return;
                    drawing = false;
                    var t = xf();
                    var list = [];
                    for (var i = 0; i < stroke.length; i++)
                        list.push(fromView(stroke[i].x, stroke[i].y, t));
                    stroke = [];
                    if (list.length >= 2) {
                        list = simplify(list, smoothing(), 0.002 + 0.006 * smoothing());
                        save(list);
                    }
                    canvas.requestPaint();
                }
                onClicked: mouse => {
                    if (filter.get('pattistudio:draw') === 'freehand')
                        return;
                    var t = xf();
                    var p = fromView(mouse.x, mouse.y, t);
                    var list = pts.slice();
                    if ((mouse.modifiers & Qt.ControlModifier) && list.length >= 2) {
                        // Insert on the nearest segment.
                        var best = 1e9, at = list.length;
                        var view = Qt.point(mouse.x, mouse.y);
                        for (var i = 1; i < list.length; i++) {
                            var d = segmentDistance(view, toView(list[i - 1], t), toView(list[i], t));
                            if (d < best) {
                                best = d;
                                at = i;
                            }
                        }
                        list.splice(at, 0, p);
                    } else {
                        list.push(p);
                    }
                    save(list);
                }
            }

            Repeater {
                model: vui.pts

                Rectangle {
                    id: handle

                    property var where: toView(modelData, xf())

                    x: where.x - width / 2
                    y: where.y - height / 2
                    width: handleSize
                    height: handleSize
                    radius: handleSize / 2
                    color: index === 0 ? '#3ad16b' : (index === pts.length - 1 ? '#e0202a' : 'white')
                    border.color: 'black'
                    border.width: Math.max(1, 1 / zoom)

                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.SizeAllCursor
                        drag.target: parent
                        drag.threshold: 0
                        onClicked: mouse => {
                            if (mouse.button === Qt.RightButton) {
                                var list = pts.slice();
                                list.splice(index, 1);
                                save(list);
                            }
                        }
                        onDoubleClicked: {
                            var list = pts.slice();
                            list.splice(index, 1);
                            save(list);
                        }
                        onPositionChanged: {
                            canvas.requestPaint();
                        }
                        onReleased: mouse => {
                            if (mouse.button !== Qt.LeftButton)
                                return;
                            var list = pts.slice();
                            list[index] = fromView(handle.x + handle.width / 2, handle.y + handle.height / 2, xf());
                            save(list);
                        }
                    }
                }
            }
        }
    }

    Connections {
        function onChanged() {
            load();
        }

        function onPropertyChanged(name) {
            load();
        }

        target: filter
    }

    Connections {
        function onPositionChanged() {
            load();
        }

        target: producer
    }
}
