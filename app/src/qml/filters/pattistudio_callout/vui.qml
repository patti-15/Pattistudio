/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Gaming Toolkit: Callout handles on the player. The red target is the
 * anchor point, the outlined rectangle the text box (drag anywhere inside
 * it) and the small square on the line its bend. When the target or the
 * box has keyframes, a drag adds or moves the keyframe at the playhead, so
 * a moving character can be followed by hand.
 */
import QtQuick
import Shotcut.Controls as Shotcut

Shotcut.VuiBase {
    id: vui

    property real zoom: (video.zoom > 0) ? video.zoom : 1
    property int handleSize: Math.max(Math.round(18 / zoom), 8)
    property point anchor: Qt.point(0.42, 0.55)
    property point box: Qt.point(0.58, 0.22)
    property real boxW: 0.3
    property real boxH: 0.12
    property real bend: 0.5
    property bool blockUpdate: false

    function getPosition() {
        return Math.max(producer.position - (filter.in - producer.in), 0);
    }

    function load() {
        var pos = getPosition();
        blockUpdate = true;
        anchor = Qt.point(filter.getDouble('anchor_x', pos), filter.getDouble('anchor_y', pos));
        box = Qt.point(filter.getDouble('box_x', pos), filter.getDouble('box_y', pos));
        boxW = filter.getDouble('box_width');
        // With "fit to text" the real height follows the text; show a guide.
        boxH = filter.getDouble('auto_size') !== 0 ? Math.max(0.06, filter.getDouble('font_size') * 2.2 / profile.height) : filter.getDouble('box_height');
        bend = filter.get('bend') === '' ? 0.5 : filter.getDouble('bend');
        blockUpdate = false;
    }

    // Dragging breaks the position bindings; put them back.
    function rebind() {
        boxRect.x = Qt.binding(function () {
            return box.x * videoItem.width;
        });
        boxRect.y = Qt.binding(function () {
            return box.y * videoItem.height;
        });
        anchorHandle.x = Qt.binding(function () {
            return anchor.x * videoItem.width - anchorHandle.width / 2;
        });
        anchorHandle.y = Qt.binding(function () {
            return anchor.y * videoItem.height - anchorHandle.height / 2;
        });
        bendHandle.x = Qt.binding(function () {
            return bendHandle.a.x + (bendHandle.b.x - bendHandle.a.x) * bend - bendHandle.width / 2;
        });
        bendHandle.y = Qt.binding(function () {
            return bendHandle.a.y + (bendHandle.b.y - bendHandle.a.y) * bend - bendHandle.height / 2;
        });
        load();
    }

    function setKey(name, value) {
        if (filter.keyframeCount(name) > 0)
            filter.set(name, value, getPosition());
        else
            filter.set(name, value);
    }

    Component.onCompleted: {
        load();
        application.showStatusMessage(qsTr('Drag the red target onto what you point at and the box where the text goes.'));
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

            Rectangle {
                id: boxRect

                x: box.x * videoItem.width
                y: box.y * videoItem.height
                width: boxW * videoItem.width
                height: boxH * videoItem.height
                color: 'transparent'
                border.color: 'white'
                border.width: Math.max(1, 1.5 / zoom)
                opacity: 0.8

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeAllCursor
                    drag.target: parent
                    drag.threshold: 0
                    onReleased: {
                        setKey('box_x', boxRect.x / videoItem.width);
                        setKey('box_y', boxRect.y / videoItem.height);
                        rebind();
                    }
                }
            }

            Rectangle {
                id: bendHandle

                property point a: Qt.point(anchor.x * videoItem.width, anchor.y * videoItem.height)
                property point b: Qt.point((box.x + boxW / 2) * videoItem.width, (box.y + boxH / 2) * videoItem.height)

                x: a.x + (b.x - a.x) * bend - width / 2
                y: a.y + (b.y - a.y) * bend - height / 2
                width: handleSize * 0.7
                height: handleSize * 0.7
                color: 'white'
                border.color: 'black'

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    drag.target: parent
                    drag.threshold: 0
                    onReleased: {
                        var a = bendHandle.a, b = bendHandle.b;
                        var px = bendHandle.x + bendHandle.width / 2, py = bendHandle.y + bendHandle.height / 2;
                        var dx = b.x - a.x, dy = b.y - a.y;
                        var len2 = dx * dx + dy * dy;
                        var t = len2 > 0 ? ((px - a.x) * dx + (py - a.y) * dy) / len2 : 0.5;
                        filter.set('bend', Math.max(0, Math.min(1, t)));
                        rebind();
                    }
                }
            }

            Rectangle {
                id: anchorHandle

                x: anchor.x * videoItem.width - width / 2
                y: anchor.y * videoItem.height - height / 2
                width: handleSize
                height: handleSize
                radius: width / 2
                color: '#e01f3d'
                border.color: 'white'
                border.width: Math.max(1, 2 / zoom)

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.CrossCursor
                    drag.target: parent
                    drag.threshold: 0
                    onReleased: {
                        setKey('anchor_x', (anchorHandle.x + anchorHandle.width / 2) / videoItem.width);
                        setKey('anchor_y', (anchorHandle.y + anchorHandle.height / 2) / videoItem.height);
                        rebind();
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
