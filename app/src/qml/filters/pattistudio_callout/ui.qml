/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Gaming Toolkit: Callout settings (Effect Controls). The target, the box
 * and the line's bend are dragged on the player (vui.qml).
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut

Shotcut.KeyframableFilter {
    id: root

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

    component Choice: RowLayout {
        property string key
        property string label
        property var values: []
        property var labels: []

        function load() {
            combo.currentIndex = Math.max(0, values.indexOf(filter.get(key)));
        }

        Layout.fillWidth: true
        Component.onCompleted: root.rows.push(this)

        Label {
            text: label
            Layout.preferredWidth: 120
            horizontalAlignment: Text.AlignRight
        }

        Shotcut.ComboBox {
            id: combo

            implicitWidth: 180
            model: labels
            onActivated: filter.set(key, values[currentIndex])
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
            Layout.preferredWidth: 120
        }

        CheckBox {
            id: box

            text: label
            onToggled: filter.set(key, checked ? 1 : 0)
        }
    }

    component Section: Label {
        font.bold: true
        topPadding: 8
        Layout.fillWidth: true
    }

    function setControls() {
        blockUpdate = true;
        for (var i = 0; i < rows.length; i++)
            rows[i].load();
        if (textArea.text !== filter.get('text'))
            textArea.text = filter.get('text');
        var family = filter.get('font');
        var index = fontCombo.model.indexOf(family);
        fontCombo.currentIndex = index;
        fontCombo.editText = family;
        trackCheck.checked = filter.keyframeCount('anchor_x') > 0;
        boxKeysCheck.checked = filter.keyframeCount('box_x') > 0;
        opacityKeys.checked = filter.keyframeCount('opacity') > 0;
        opacitySlider.value = filter.getDouble('opacity', getPosition()) * 100;
        blockUpdate = false;
    }

    function updateSimpleKeyframes() {
        setControls();
    }

    keyframableParameters: ['anchor_x', 'anchor_y', 'box_x', 'box_y', 'opacity']
    startValues: [0.42, 0.55, 0.58, 0.22, 1]
    middleValues: [0.42, 0.55, 0.58, 0.22, 1]
    endValues: [0.42, 0.55, 0.58, 0.22, 1]
    width: 420
    height: layout.implicitHeight + 16
    Component.onCompleted: {
        if (filter.isNew)
            filter.savePreset(['text', 'font', 'font_size', 'font_weight', 'align', 'text_color', 'bg_color', 'bg_opacity', 'border_color', 'border_width', 'corner_radius', 'padding', 'shadow', 'glow', 'glow_color', 'auto_size', 'box_width', 'box_height', 'anchor_style', 'anchor_size', 'anchor_color', 'anchor_opacity', 'anchor_outline_color', 'anchor_outline', 'anchor_glow', 'line_style', 'line_style_dash', 'line_color', 'line_width', 'line_opacity', 'line_glow', 'line_length', 'bend', 'anchor_in', 'anchor_delay', 'line_in', 'line_delay', 'box_in', 'box_delay', 'text_in', 'text_delay', 'out', 'out_duration']);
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
                Layout.preferredWidth: 120
                horizontalAlignment: Text.AlignRight
            }

            Shotcut.Preset {
                Layout.fillWidth: true
                parameters: ['text', 'font', 'font_size', 'font_weight', 'align', 'text_color', 'bg_color', 'bg_opacity', 'border_color', 'border_width', 'corner_radius', 'padding', 'shadow', 'glow', 'glow_color', 'auto_size', 'box_width', 'box_height', 'anchor_style', 'anchor_size', 'anchor_color', 'anchor_opacity', 'anchor_outline_color', 'anchor_outline', 'anchor_glow', 'line_style', 'line_style_dash', 'line_color', 'line_width', 'line_opacity', 'line_glow', 'line_length', 'bend', 'anchor_in', 'anchor_delay', 'line_in', 'line_delay', 'box_in', 'box_delay', 'text_in', 'text_delay', 'out', 'out_duration']
                onPresetSelected: setControls()
            }
        }

        Section {
            text: qsTr('Text box')
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 80

            TextArea {
                id: textArea

                wrapMode: TextEdit.Wrap
                placeholderText: qsTr('Callout text')
                onTextChanged: {
                    if (!root.blockUpdate && text !== filter.get('text'))
                        filter.set('text', text);
                }
            }
        }

        RowLayout {
            Label {
                text: qsTr('Font')
                Layout.preferredWidth: 120
                horizontalAlignment: Text.AlignRight
            }

            Shotcut.ComboBox {
                id: fontCombo

                Layout.fillWidth: true
                editable: true
                model: Qt.fontFamilies()
                onActivated: filter.set('font', currentText)
                onAccepted: filter.set('font', editText)
            }
        }

        Num {
            key: 'font_size'
            label: qsTr('Font size')
            minimum: 8
            maximum: 200
            suffix: ' px'
        }

        Choice {
            key: 'font_weight'
            label: qsTr('Font weight')
            values: ['normal', 'bold', 'black']
            labels: [qsTr('Normal'), qsTr('Bold'), qsTr('Black')]
        }

        Choice {
            key: 'align'
            label: qsTr('Alignment')
            values: ['left', 'center', 'right']
            labels: [qsTr('Left'), qsTr('Center'), qsTr('Right')]
        }

        Col {
            key: 'text_color'
            label: qsTr('Text color')
        }

        Col {
            key: 'bg_color'
            label: qsTr('Background')
        }

        Num {
            key: 'bg_opacity'
            label: qsTr('Background opacity')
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
            maximum: 30
            decimals: 1
            suffix: ' px'
        }

        Num {
            key: 'corner_radius'
            label: qsTr('Corner radius')
            maximum: 80
            suffix: ' px'
        }

        Num {
            key: 'padding'
            label: qsTr('Padding')
            maximum: 120
            suffix: ' px'
        }

        Check {
            key: 'auto_size'
            label: qsTr('Fit the box to the text')
        }

        Num {
            key: 'box_width'
            label: qsTr('Box width')
            minimum: 2
            maximum: 100
            factor: 100
            suffix: ' %'
        }

        Num {
            key: 'box_height'
            label: qsTr('Box height')
            minimum: 2
            maximum: 100
            factor: 100
            suffix: ' %'
        }

        Num {
            key: 'shadow'
            label: qsTr('Shadow')
        }

        Num {
            key: 'glow'
            label: qsTr('Glow')
        }

        Col {
            key: 'glow_color'
            label: qsTr('Glow color')
        }

        RowLayout {
            Item {
                Layout.preferredWidth: 120
            }

            CheckBox {
                id: boxKeysCheck

                text: qsTr('Move the box with keyframes')
                onToggled: {
                    var pos = getPosition();
                    toggleKeyframes(checked, 'box_x', filter.getDouble('box_x', pos));
                    toggleKeyframes(checked, 'box_y', filter.getDouble('box_y', pos));
                }
            }
        }

        Section {
            text: qsTr('Target (anchor point)')
        }

        Choice {
            key: 'anchor_style'
            label: qsTr('Style')
            values: ['circle', 'dot', 'ring', 'crosshair', 'none']
            labels: [qsTr('Circle'), qsTr('Dot'), qsTr('Ring'), qsTr('Crosshair'), qsTr('None')]
        }

        Num {
            key: 'anchor_size'
            label: qsTr('Size')
            minimum: 4
            maximum: 200
            suffix: ' px'
        }

        Col {
            key: 'anchor_color'
            label: qsTr('Color')
        }

        Num {
            key: 'anchor_opacity'
            label: qsTr('Opacity')
            factor: 100
            suffix: ' %'
        }

        Col {
            key: 'anchor_outline_color'
            label: qsTr('Outline color')
        }

        Num {
            key: 'anchor_outline'
            label: qsTr('Outline')
            maximum: 20
            decimals: 1
            suffix: ' px'
        }

        Num {
            key: 'anchor_glow'
            label: qsTr('Glow')
        }

        RowLayout {
            Item {
                Layout.preferredWidth: 120
            }

            CheckBox {
                id: trackCheck

                text: qsTr('Follow a moving target with keyframes')
                onToggled: {
                    var pos = getPosition();
                    toggleKeyframes(checked, 'anchor_x', filter.getDouble('anchor_x', pos));
                    toggleKeyframes(checked, 'anchor_y', filter.getDouble('anchor_y', pos));
                    if (checked)
                        application.showStatusMessage(qsTr('Move the playhead and drag the target on the player: each drag adds a keyframe; the line follows.'));
                }
            }
        }

        Section {
            text: qsTr('Connector line')
        }

        Choice {
            key: 'line_style'
            label: qsTr('Shape')
            values: ['straight', 'elbow', 'curved', 'none']
            labels: [qsTr('Straight'), qsTr('Elbow'), qsTr('Curved'), qsTr('None')]
        }

        Choice {
            key: 'line_style_dash'
            label: qsTr('Line')
            values: ['solid', 'dashed']
            labels: [qsTr('Solid'), qsTr('Dashed')]
        }

        Col {
            key: 'line_color'
            label: qsTr('Color')
        }

        Num {
            key: 'line_width'
            label: qsTr('Thickness')
            minimum: 1
            maximum: 40
            decimals: 1
            suffix: ' px'
        }

        Num {
            key: 'line_opacity'
            label: qsTr('Opacity')
            factor: 100
            suffix: ' %'
        }

        Num {
            key: 'line_glow'
            label: qsTr('Glow')
        }

        Num {
            key: 'line_length'
            label: qsTr('Line length')
            suffix: ' %'
        }

        Num {
            key: 'bend'
            label: qsTr('Bend')
            factor: 100
            suffix: ' %'
        }

        Section {
            text: qsTr('Animation')
        }

        Num {
            key: 'anchor_delay'
            label: qsTr('Target delay')
            maximum: 10
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'anchor_in'
            label: qsTr('Target duration')
            maximum: 5
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'line_delay'
            label: qsTr('Line delay')
            maximum: 10
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'line_in'
            label: qsTr('Line duration')
            maximum: 5
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'box_delay'
            label: qsTr('Box delay')
            maximum: 10
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'box_in'
            label: qsTr('Box duration')
            maximum: 5
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'text_delay'
            label: qsTr('Text delay')
            maximum: 10
            decimals: 2
            suffix: ' s'
        }

        Num {
            key: 'text_in'
            label: qsTr('Text duration')
            maximum: 5
            decimals: 2
            suffix: ' s'
        }

        Check {
            key: 'out'
            label: qsTr('Exit animation (reverse order) at the end of the clip')
        }

        Num {
            key: 'out_duration'
            label: qsTr('Exit duration')
            maximum: 5
            decimals: 2
            suffix: ' s'
        }

        RowLayout {
            Label {
                text: qsTr('Opacity')
                Layout.preferredWidth: 120
                horizontalAlignment: Text.AlignRight
            }

            Shotcut.SliderSpinner {
                id: opacitySlider

                Layout.fillWidth: true
                minimumValue: 0
                maximumValue: 100
                suffix: ' %'
                onValueChanged: updateFilter('opacity', value / 100, opacityKeys, getPosition())
            }

            Shotcut.KeyframesButton {
                id: opacityKeys

                onToggled: toggleKeyframes(checked, 'opacity', opacitySlider.value / 100)
            }
        }

        Label {
            text: qsTr('On the player: drag the red target onto what you point at, drag the box where the text goes, and drag the small square to bend the line.')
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
