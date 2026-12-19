/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Particles settings (Effect Controls).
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

    keyframableParameters: ['size', 'glow', 'twinkle', 'speed', 'angle', 'spread', 'wobble', 'life', 'area_x', 'area_y', 'area_w', 'area_h', 'opacity']
    startValues: [4.0, 0.6, 0.5, 1.0, -90, 25, 0.5, 3.0, 0, 0, 1, 1, 1.0]
    middleValues: [4.0, 0.6, 0.5, 1.0, -90, 25, 0.5, 3.0, 0, 0, 1, 1, 1.0]
    endValues: [4.0, 0.6, 0.5, 1.0, -90, 25, 0.5, 3.0, 0, 0, 1, 1, 1.0]
    width: 420
    height: layout.implicitHeight + 16
    Component.onCompleted: {
        if (filter.isNew)
            filter.savePreset(['style', 'color', 'color2', 'count', 'size', 'glow', 'twinkle', 'speed', 'angle', 'spread', 'wobble', 'life', 'area_x', 'area_y', 'area_w', 'area_h', 'seed', 'opacity']);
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
                parameters: ['style', 'color', 'color2', 'count', 'size', 'glow', 'twinkle', 'speed', 'angle', 'spread', 'wobble', 'life', 'area_x', 'area_y', 'area_w', 'area_h', 'seed', 'opacity']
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

        Choice {
            key: 'style'
            label: qsTr('Style')
            values: ['embers', 'sparks', 'dust', 'snow', 'magic']
            labels: [qsTr('Embers'), qsTr('Sparks'), qsTr('Dust'), qsTr('Snow'), qsTr('Magic')]
            onPicked: function(value) {
                if (value === 'snow') filter.set('angle', 100);
                else if (value === 'dust') filter.set('angle', -60);
                else filter.set('angle', -90);
                setControls();
            }
        }

        Col {
            key: 'color'
            label: qsTr('Colour')
        }

        Col {
            key: 'color2'
            label: qsTr('Second colour')
        }

        Num {
            key: 'count'
            label: qsTr('Count')
            minimum: 1
            maximum: 2000
            decimals: 0
            suffix: ''
            factor: 1
            keyed: false
        }

        Num {
            key: 'size'
            label: qsTr('Size')
            minimum: 1
            maximum: 40
            decimals: 1
            suffix: ' px'
            factor: 1
            keyed: true
        }

        Num {
            key: 'glow'
            label: qsTr('Glow')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'twinkle'
            label: qsTr('Twinkle')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Section {
            text: qsTr('Motion')
        }

        Num {
            key: 'speed'
            label: qsTr('Speed')
            minimum: 0
            maximum: 500
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'angle'
            label: qsTr('Direction')
            minimum: -180
            maximum: 180
            decimals: 0
            suffix: ' °'
            factor: 1
            keyed: true
        }

        Num {
            key: 'spread'
            label: qsTr('Spread')
            minimum: 0
            maximum: 360
            decimals: 0
            suffix: ' °'
            factor: 1
            keyed: true
        }

        Num {
            key: 'wobble'
            label: qsTr('Sway')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'life'
            label: qsTr('Life')
            minimum: 0.2
            maximum: 20
            decimals: 1
            suffix: ' s'
            factor: 1
            keyed: true
        }

        Section {
            text: qsTr('Where they start')
        }

        Num {
            key: 'area_x'
            label: qsTr('Left')
            minimum: -50
            maximum: 150
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'area_y'
            label: qsTr('Top')
            minimum: -50
            maximum: 150
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'area_w'
            label: qsTr('Width')
            minimum: 0
            maximum: 200
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'area_h'
            label: qsTr('Height')
            minimum: 0
            maximum: 200
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Num {
            key: 'seed'
            label: qsTr('Pattern')
            minimum: 1
            maximum: 999
            decimals: 0
            suffix: ''
            factor: 1
            keyed: false
        }

        Num {
            key: 'opacity'
            label: qsTr('Opacity')
            minimum: 0
            maximum: 100
            decimals: 0
            suffix: ' %'
            factor: 100
            keyed: true
        }

        Label {
            text: qsTr('Direction: -90 ° is up, 90 ° is down. Narrow the start area to make particles rise from one place, for example only the bottom or behind a character. Particles add light, so they also work on a transparent track above the video.')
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
