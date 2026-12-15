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

Item {
    id: root

    // Projects the frame corners after rotating the picture around its
    // vertical axis (swivel) and horizontal axis (tilt), then pushing it away
    // from the camera (distance), and writes them to frei0r.c0rners. That
    // plugin maps a frame coordinate n (0..1) to the parameter (n + 1) / 3.
    property bool busy: true
    readonly property int frame: producer.position - (filter.in - producer.in)
    property bool animated: false
    property bool keyed: false
    function refresh() {
        if (busy) return;
        busy = true;
        animated = filter.keyframeCount('shotcut:swivel') > 0;
        keyed = animated && filter.getPrevKeyframePosition('shotcut:swivel', frame + 1) === frame;
        const pos = animated ? Math.max(0, frame) : -1;
        swivelSlider.value = filter.getDouble('shotcut:swivel', pos);
        tiltSlider.value = filter.getDouble('shotcut:tilt', pos);
        distanceSlider.value = filter.getDouble('shotcut:distance', pos);
        busy = false;
    }
    onFrameChanged: refresh()
    Connections {
        target: filter
        function onChanged() { root.refresh(); }
    }
    function edit(addKey) {
        if (busy) return;
        busy = true;
        const pos = animated || addKey ? frame : -1;
        filter.startUndoParameterCommand(qsTr('3D Pose'));
        filter.set('shotcut:swivel', swivelSlider.value, pos);
        filter.set('shotcut:tilt', tiltSlider.value, pos);
        filter.set('shotcut:distance', distanceSlider.value, pos);
        updateCorners(pos);
        filter.endUndoCommand();
        busy = false;
        refresh();
    }
    function updateCorners(pos) {
        const w = profile.width;
        const h = profile.height;
        const s = swivelSlider.value * Math.PI / 180;
        const t = tiltSlider.value * Math.PI / 180;
        const f = 2 * Math.max(w, h);
        const dz = distanceSlider.value / 100 * 2 * f;
        const points = [[-w / 2, -h / 2], [w / 2, -h / 2], [w / 2, h / 2], [-w / 2, h / 2]];
        for (let i = 0; i < 4; i++) {
            const x = points[i][0];
            const y = points[i][1];
            const x1 = x * Math.cos(s);
            const z1 = -x * Math.sin(s);
            const y2 = y * Math.cos(t) - z1 * Math.sin(t);
            const z2 = y * Math.sin(t) + z1 * Math.cos(t);
            const scale = f / Math.max(f + z2 + dz, 1);
            const nx = x1 * scale / w + 0.5;
            const ny = y2 * scale / h + 0.5;
            filter.set(String(2 * i), (nx + 1) / 3, pos);
            filter.set(String(2 * i + 1), (ny + 1) / 3, pos);
        }
    }

    width: 350
    height: 195
    Component.onCompleted: {
        if (filter.isNew) {
            filter.set('shotcut:swivel', 0);
            filter.set('shotcut:tilt', 0);
            filter.set('shotcut:distance', 0);
            filter.set('8', 0); // no stretch
            filter.set('11', 2 / 6); // bilinear interpolation
            filter.set('12', 1); // transparent background
            filter.set('13', 0.01); // feathering
            filter.set('14', 0.5); // minimum of source and projected alpha
            updateCorners(-1);
            filter.savePreset(preset.parameters);
        }
        busy = false;
        refresh();
    }

    GridLayout {
        enabled: !root.animated || (root.frame >= 0 && root.frame < filter.duration)
        columns: 3
        anchors.fill: parent
        anchors.margins: 8

        Label {
            text: qsTr('Preset')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.Preset {
            id: preset

            Layout.columnSpan: 2
            parameters: ['shotcut:swivel', 'shotcut:tilt', 'shotcut:distance']
            enabled: !root.animated
            onPresetSelected: { root.refresh(); root.edit(false); }
        }

        Label {
            text: qsTr('Swivel')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: swivelSlider

            minimumValue: -80
            maximumValue: 80
            suffix: ' °'
            onValueChanged: root.edit(false)
        }

        Shotcut.UndoButton {
            onClicked: swivelSlider.value = 0
        }

        Label {
            text: qsTr('Tilt')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: tiltSlider

            minimumValue: -80
            maximumValue: 80
            suffix: ' °'
            onValueChanged: root.edit(false)
        }

        Shotcut.UndoButton {
            onClicked: tiltSlider.value = 0
        }

        Label {
            text: qsTr('Distance to Image')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: distanceSlider

            minimumValue: 0
            maximumValue: 100
            onValueChanged: root.edit(false)
        }

        Shotcut.UndoButton {
            onClicked: distanceSlider.value = 0
        }

        Label { text: qsTr('3D Pose') }
        RowLayout {
            Layout.columnSpan: 2
            Button {
                text: root.keyed ? '◆' : '◇  ' + qsTr('Add key')
                enabled: root.frame >= 0 && root.frame < filter.duration && !root.keyed
                onClicked: root.edit(true)
                ToolTip.visible: hovered
                ToolTip.text: qsTr('Add a pose, then seek and adjust. Move or delete poses in Keyframes.')
            }
            CheckBox {
                text: qsTr('Keep alpha')
                checked: filter.getDouble('14') === 0.5
                onClicked: filter.set('14', checked ? 0.5 : 0)
            }
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
