/*
 * Copyright (c) 2026 Patti'studio contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut

// Patti'studio Zoom Focus: draw a box on the player and the clip zooms into
// it, with an eased zoom in at the start and an eased zoom out at the end.
// The keyframes of the affine filter are written from the box and the two
// times; the box itself is kept in pattistudio.focus (pixels).
Item {
    id: root

    property bool editing: false

    function fps() {
        return profile.fps > 0 ? profile.fps : 25;
    }

    function neutral() {
        return '0%/0%:100%x100%';
    }

    function zoomedRect() {
        const W = profile.width, H = profile.height;
        let f = filter.getRect('pattistudio.focus');
        if (f.width <= 0 || f.height <= 0)
            f = Qt.rect(W * 0.25, H * 0.25, W * 0.5, H * 0.5);
        let s = Math.min(W / f.width, H / f.height);
        s = Math.max(1, Math.min(8, s));
        if (wholeCheck.checked && s >= 2)
            s = Math.floor(s);
        const rw = W * s, rh = H * s;
        let rx = W / 2 - (f.x + f.width / 2) * s;
        let ry = H / 2 - (f.y + f.height / 2) * s;
        // Keep the frame covered: no empty border at the edges.
        rx = Math.min(0, Math.max(W - rw, rx));
        ry = Math.min(0, Math.max(H - rh, ry));
        return (100 * rx / W).toFixed(3) + '%/' + (100 * ry / H).toFixed(3) + '%:' + (100 * s).toFixed(3) + '%x' + (100 * s).toFixed(3) + '%';
    }

    function build() {
        if (editing) {
            filter.set('transition.rect', neutral());
            return;
        }
        const d = Math.max(2, filter.duration);
        const end = d - 1;
        let nIn = Math.round(inSpinner.value * fps());
        let nOut = Math.round(outSpinner.value * fps());
        if (nIn + nOut > end) {
            const k = end / Math.max(1, nIn + nOut);
            nIn = Math.floor(nIn * k);
            nOut = Math.floor(nOut * k);
        }
        const z = zoomedRect();
        let keys = [];
        if (nIn > 0)
            keys.push('0i=' + neutral(), nIn + 'i=' + z);
        else
            keys.push('0=' + z);
        if (nOut > 0) {
            keys.push((end - nOut) + 'i=' + z);
            keys.push(end + '=' + neutral());
        }
        filter.set('transition.rect', keys.join(';'));
        filter.set('pattistudio.in', inSpinner.value);
        filter.set('pattistudio.out', outSpinner.value);
        filter.set('pattistudio.whole', wholeCheck.checked ? 1 : 0);
    }

    function setEditing(on) {
        editing = on;
        filter.set('_pattistudio.editing', on ? 1 : 0);
        build();
    }

    width: 350
    height: 170
    Component.onCompleted: {
        if (filter.isNew) {
            const W = profile.width, H = profile.height;
            filter.set('transition.fill', 1);
            filter.set('transition.distort', 0);
            filter.set('transition.valign', 'middle');
            filter.set('transition.halign', 'center');
            filter.set('transition.threads', 0);
            filter.set('background', 'color:#00000000');
            filter.set('pattistudio.focus', Qt.rect(Math.round(W * 0.3), Math.round(H * 0.3), Math.round(W * 0.4), Math.round(H * 0.4)));
        }
        inSpinner.value = filter.isNew || filter.get('pattistudio.in') === '' ? 0.3 : filter.getDouble('pattistudio.in');
        outSpinner.value = filter.isNew || filter.get('pattistudio.out') === '' ? 0.3 : filter.getDouble('pattistudio.out');
        wholeCheck.checked = filter.getDouble('pattistudio.whole') > 0;
        filter.set('_pattistudio.editing', 0);
        if (filter.isNew)
            build();
    }
    Component.onDestruction: {
        if (editing) {
            editing = false;
            build();
        }
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: 8
        columns: 2

        Button {
            id: editButton

            Layout.columnSpan: 2
            checkable: true
            checked: root.editing
            text: root.editing ? qsTr('Done') : qsTr('Edit Focus Box')
            onClicked: root.setEditing(checked)
            Shotcut.HoverTip {
                text: qsTr('Shows the whole frame with the box. Drag the box (hold Shift to move it) over what should fill the screen, then click Done.')
            }
        }

        Label {
            text: qsTr('Zoom in')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: inSpinner

            minimumValue: 0
            maximumValue: 2
            decimals: 2
            stepSize: 0.05
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Zoom out')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: outSpinner

            minimumValue: 0
            maximumValue: 2
            decimals: 2
            stepSize: 0.05
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        CheckBox {
            id: wholeCheck

            Layout.columnSpan: 2
            text: qsTr('Whole-number zoom (keeps pixel art even)')
            onToggled: buildTimer.restart()
        }

        Label {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: '#8a8a92'
            font.pointSize: 9
            text: qsTr('0 s is a hard zoom cut. Trim the clip (or split it) to choose when the zoom happens.')
        }

        Item {
            Layout.fillHeight: true
        }
    }

    Timer {
        id: buildTimer

        interval: 150
        onTriggered: root.build()
    }

    Connections {
        function onInChanged() {
            buildTimer.restart();
        }

        function onOutChanged() {
            buildTimer.restart();
        }

        target: filter
    }
}
