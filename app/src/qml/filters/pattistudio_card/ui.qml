/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Gaming Toolkit: Info Card settings (Effect Controls). The card of the
 * Cheap / Mid / Expensive template; its text is in the Text filters below it.
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut

Item {
    id: root

    property bool blockUpdate: true
    property var rows: []

    component Num: RowLayout {
        property string key
        property string label
        property real minimum: 0
        property real maximum: 100
        property int decimals: 0
        property string suffix: ''
        property real factor: 1

        function load() {
            slider.value = filter.getDouble(key) * factor;
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Label {
            text: label
            Layout.preferredWidth: 120
            horizontalAlignment: Text.AlignRight
        }

        Shotcut.SliderSpinner {
            id: slider

            Layout.fillWidth: true
            minimumValue: minimum
            maximumValue: maximum
            decimals: parent.decimals
            suffix: parent.suffix
            onValueChanged: {
                if (!root.blockUpdate)
                    filter.set(key, value / factor);
            }
        }
    }

    component Col: RowLayout {
        property string key
        property string label

        function load() {
            picker.value = filter.getColor(key);
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Label {
            text: label
            Layout.preferredWidth: 120
            horizontalAlignment: Text.AlignRight
        }

        Shotcut.ColorPicker {
            id: picker

            alpha: true
            onValueChanged: {
                if (!root.blockUpdate)
                    filter.set(key, Qt.color(value));
            }
        }

        Item {
            Layout.fillWidth: true
        }
    }

    // The card rectangle: "x y width height" as fractions of the frame.
    component RectPart: RowLayout {
        property int part
        property string label

        function load() {
            var r = (filter.get('rect') || '0.1 0.1 0.8 0.8').split(' ');
            slider.value = parseFloat(r[part]) * 100;
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Label {
            text: label
            Layout.preferredWidth: 120
            horizontalAlignment: Text.AlignRight
        }

        Shotcut.SliderSpinner {
            id: slider

            Layout.fillWidth: true
            minimumValue: -50
            maximumValue: 150
            decimals: 1
            suffix: ' %'
            onValueChanged: {
                if (root.blockUpdate)
                    return;
                var r = (filter.get('rect') || '0.1 0.1 0.8 0.8').split(' ');
                r[part] = (value / 100).toFixed(4);
                filter.set('rect', r.join(' '));
            }
        }
    }

    function setControls() {
        blockUpdate = true;
        for (var i = 0; i < rows.length; i++)
            rows[i].load();
        blockUpdate = false;
    }

    width: 420
    height: layout.implicitHeight + 16
    Component.onCompleted: setControls()

    ColumnLayout {
        id: layout

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8

        RectPart {
            part: 0
            label: qsTr('Left')
        }

        RectPart {
            part: 1
            label: qsTr('Top')
        }

        RectPart {
            part: 2
            label: qsTr('Width')
        }

        RectPart {
            part: 3
            label: qsTr('Height')
        }

        Col {
            key: 'color'
            label: qsTr('Color')
        }

        Num {
            key: 'opacity'
            label: qsTr('Opacity')
            factor: 100
            suffix: ' %'
        }

        Col {
            key: 'border_color'
            label: qsTr('Border color')
        }

        Num {
            key: 'border_width'
            label: qsTr('Border width')
            maximum: 40
            suffix: ' px'
        }

        Num {
            key: 'radius'
            label: qsTr('Corner radius')
            maximum: 200
            suffix: ' px'
        }

        Num {
            key: 'shadow'
            label: qsTr('Shadow')
            suffix: ' %'
        }

        Col {
            key: 'header_color'
            label: qsTr('Header color')
        }

        Num {
            key: 'header_height'
            label: qsTr('Header height')
            factor: 100
            suffix: ' %'
        }
    }

    Connections {
        function onChanged() {
            setControls();
        }

        target: filter
    }
}
