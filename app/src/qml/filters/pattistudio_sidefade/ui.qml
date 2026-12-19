/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Side Fade settings (Effect Controls).
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut

Shotcut.KeyframableFilter {
    id: root

    property var rows: []

    // A number; `keyed` ones can be animated with keyframes.
    component Num: RowLayout {
        property string key
        property string label
        property real minimum: 0
        property real maximum: 100
        property int decimals: 0
        property string suffix: ''
        property real factor: 1
        property bool keyed: false

        function load() {
            slider.value = filter.getDouble(key, getPosition()) * factor;
            keys.checked = keyed && filter.keyframeCount(key) > 0;
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Label {
            text: label
            Layout.preferredWidth: 110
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
                if (root.blockUpdate)
                    return;
                if (keyed)
                    updateFilter(key, value / factor, keys, getPosition());
                else
                    filter.set(key, value / factor);
            }
        }

        Shotcut.KeyframesButton {
            id: keys

            visible: keyed
            onToggled: toggleKeyframes(checked, key, slider.value / factor)
        }

        Item {
            visible: !keyed
            Layout.preferredWidth: 22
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
            Layout.preferredWidth: 110
            horizontalAlignment: Text.AlignRight
        }

        Shotcut.ColorPicker {
            id: picker

            alpha: false
            onValueChanged: {
                if (!root.blockUpdate)
                    filter.set(key, Qt.color(value));
            }
        }

        Item {
            Layout.fillWidth: true
        }
    }

    component Choice: RowLayout {
        property string key
        property string label
        property var values: []
        property var labels: []
        signal picked(string value)

        function load() {
            combo.currentIndex = Math.max(0, values.indexOf(filter.get(key)));
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Label {
            text: label
            Layout.preferredWidth: 110
            horizontalAlignment: Text.AlignRight
        }

        Shotcut.ComboBox {
            id: combo

            implicitWidth: 180
            model: labels
            onActivated: {
                filter.set(key, values[currentIndex]);
                picked(values[currentIndex]);
            }
        }

        Item {
            Layout.fillWidth: true
        }
    }

    component Check: RowLayout {
        property string key
        property string label

        function load() {
            box.checked = filter.getDouble(key) !== 0;
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Item {
            Layout.preferredWidth: 110
        }

        CheckBox {
            id: box

            text: label
            onToggled: filter.set(key, checked ? 1 : 0)
        }
    }

    component Section: Label {
        font.bold: true
        topPadding: 6
        Layout.fillWidth: true
    }

    function setControls() {
        blockUpdate = true;
        for (var i = 0; i < rows.length; i++)
            rows[i].load();
        blockUpdate = false;
    }

    function updateSimpleKeyframes() {
        setControls();
    }

    keyframableParameters: ['darkness', 'desaturate', 'start', 'end']
    startValues: [0.9, 0.3, 0.1, 0.6]
    middleValues: [0.9, 0.3, 0.1, 0.6]
    endValues: [0.9, 0.3, 0.1, 0.6]
    width: 420
    height: layout.implicitHeight + 16
    Component.onCompleted: {
        if (filter.isNew)
            filter.savePreset(['color', 'darkness', 'desaturate', 'angle', 'start', 'end', 'both']);
        setControls();
    }

    ColumnLayout {
        id: layout

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8

        RowLayout {
            Label {
                text: qsTr('Preset')
                Layout.preferredWidth: 110
                horizontalAlignment: Text.AlignRight
            }

            Shotcut.Preset {
                Layout.fillWidth: true
                parameters: ['color', 'darkness', 'desaturate', 'angle', 'start', 'end', 'both']
                onBeforePresetSelected: resetSimpleKeyframes()
                onPresetSelected: {
                    initializeSimpleKeyframes();
                    setControls();
                }
            }
        }

        Section {
            text: qsTr('Look')
        }

        Col {
            key: 'color'
            label: qsTr('Colour')
        }

        Num {
            key: 'darkness'
            label: qsTr('Darkness')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'desaturate'
            label: qsTr('Take out colour')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Section {
            text: qsTr('Where')
        }

        Choice {
            key: 'angle'
            label: qsTr('Dark side')
            values: ['0', '180', '90', '270']
            labels: [qsTr('Left'), qsTr('Right'), qsTr('Top'), qsTr('Bottom')]
        }

        Num {
            key: 'start'
            label: qsTr('Fully dark until')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'end'
            label: qsTr('Clear from')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Check {
            key: 'both'
            label: qsTr('Both sides')
        }

        Label {
            text: qsTr('The picture is fully dark up to the first point and untouched after the second; between them it fades smoothly. Use it to make room for a character, a stat card or a title.')
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            opacity: 0.7
        }
    }

    Connections {
        function onChanged() {
            setControls();
        }

        function onPropertyChanged(name) {
            setControls();
        }

        target: filter
    }

    Connections {
        function onPositionChanged() {
            setControls();
        }

        target: producer
    }
}
