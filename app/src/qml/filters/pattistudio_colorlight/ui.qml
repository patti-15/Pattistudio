/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Color Light settings (Effect Controls).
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

    keyframableParameters: ['intensity', 'softness', 'flicker', 'x', 'y', 'radius_x', 'radius_y']
    startValues: [0.6, 0.6, 0.0, 0.3, 0.5, 0.35, 0.6]
    middleValues: [0.6, 0.6, 0.0, 0.3, 0.5, 0.35, 0.6]
    endValues: [0.6, 0.6, 0.0, 0.3, 0.5, 0.35, 0.6]
    width: 420
    height: layout.implicitHeight + 16
    Component.onCompleted: {
        if (filter.isNew)
            filter.savePreset(['color', 'blend', 'intensity', 'softness', 'flicker', 'x', 'y', 'radius_x', 'radius_y']);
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
                parameters: ['color', 'blend', 'intensity', 'softness', 'flicker', 'x', 'y', 'radius_x', 'radius_y']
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

        Choice {
            key: 'blend'
            label: qsTr('Blend')
            values: ['add', 'screen', 'tint']
            labels: [qsTr('Light (add)'), qsTr('Soft light (screen)'), qsTr('Tint colour only')]
        }

        Num {
            key: 'intensity'
            label: qsTr('Intensity')
            minimum: 0
            maximum: 200
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'softness'
            label: qsTr('Softness')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'flicker'
            label: qsTr('Flicker')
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

        Num {
            key: 'x'
            label: qsTr('X')
            minimum: -50
            maximum: 150
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'y'
            label: qsTr('Y')
            minimum: -50
            maximum: 150
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'radius_x'
            label: qsTr('Width')
            minimum: 1
            maximum: 150
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'radius_y'
            label: qsTr('Height')
            minimum: 1
            maximum: 150
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Label {
            text: qsTr('Put the light behind a character or a title (X and Y are where its middle is). Flicker makes it move like firelight. Tint colour only colours the picture without making it brighter.')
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
