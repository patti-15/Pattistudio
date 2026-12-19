/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Gaming Toolkit: Animated Path settings (Effect Controls). The route is
 * drawn on the player (vui.qml); everything here is a filter property, so
 * it is saved with the project and undoable.
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut

Shotcut.KeyframableFilter {
    id: root

    readonly property var keyDefaults: [100, 10, 1, 2, 0, 0, 1, 0]

    function setControls() {
        var position = getPosition();
        blockUpdate = true;
        progressSlider.value = filter.getDouble('progress', position);
        widthSlider.value = filter.getDouble('width', position);
        opacitySlider.value = filter.getDouble('opacity', position) * 100;
        outlineWidthSlider.value = filter.getDouble('outline_width', position);
        xSlider.value = filter.getDouble('offset_x', position) * 100;
        ySlider.value = filter.getDouble('offset_y', position) * 100;
        scaleSlider.value = filter.getDouble('scale', position) * 100;
        rotationSlider.value = filter.getDouble('rotation', position);
        var buttons = [progressKeys, widthKeys, opacityKeys, outlineWidthKeys, xKeys, yKeys, scaleKeys, rotationKeys];
        for (var i = 0; i < keyframableParameters.length; i++)
            buttons[i].checked = filter.animateIn <= 0 && filter.animateOut <= 0 && filter.keyframeCount(keyframableParameters[i]) > 0;

        drawCombo.currentIndex = filter.get('pattistudio:draw') === 'freehand' ? 1 : 0;
        smoothingSlider.value = filter.get('pattistudio:smoothing') === '' ? 50 : filter.getDouble('pattistudio:smoothing');
        curvedCheck.checked = filter.getDouble('curved') !== 0;
        styleCombo.currentIndex = Math.max(0, ['solid', 'dashed', 'dotted'].indexOf(filter.get('style')));
        colorPicker.value = filter.getColor('color');
        glowSlider.value = filter.getDouble('glow');
        glowColorPicker.value = filter.getColor('glow_color');
        outlineColorPicker.value = filter.getColor('outline_color');
        softnessSlider.value = filter.getDouble('softness');
        dashLengthSlider.value = filter.getDouble('dash_length');
        dashGapSlider.value = filter.getDouble('dash_gap');
        arrowCheck.checked = filter.getDouble('arrow') !== 0;
        followCheck.checked = filter.getDouble('arrow_follow') !== 0;
        arrowSizeSlider.value = filter.getDouble('arrow_size');
        arrowColorPicker.value = filter.get('arrow_color') === '' ? filter.getColor('color') : filter.getColor('arrow_color');
        arrowStyleCombo.currentIndex = Math.max(0, ['triangle', 'chevron', 'circle'].indexOf(filter.get('arrow_style')));
        modeCombo.currentIndex = filter.get('progress_mode') === 'manual' ? 1 : 0;
        durationSpin.value = filter.getDouble('duration') * 10;
        delaySpin.value = filter.getDouble('delay') * 10;
        holdSpin.value = filter.getDouble('hold') * 10;
        fadeInSpin.value = filter.getDouble('fade_in') * 10;
        fadeOutSpin.value = filter.getDouble('fade_out') * 10;
        easingCombo.currentIndex = Math.max(0, ['linear', 'ease_in', 'ease_out', 'ease_in_out'].indexOf(filter.get('easing')));
        directionCombo.currentIndex = filter.get('direction') === 'reverse' ? 1 : 0;
        blockUpdate = false;
        enableControls(isSimpleKeyframesActive());
    }

    function enableControls(enabled) {
        progressSlider.enabled = enabled && modeCombo.currentIndex === 1;
        widthSlider.enabled = enabled;
        opacitySlider.enabled = enabled;
        outlineWidthSlider.enabled = enabled;
        xSlider.enabled = enabled;
        ySlider.enabled = enabled;
        scaleSlider.enabled = enabled;
        rotationSlider.enabled = enabled;
    }

    function values() {
        return [progressSlider.value, widthSlider.value, opacitySlider.value / 100, outlineWidthSlider.value, xSlider.value / 100, ySlider.value / 100, scaleSlider.value / 100, rotationSlider.value];
    }

    function updateSimpleKeyframes() {
        setControls();
        var buttons = [progressKeys, widthKeys, opacityKeys, outlineWidthKeys, xKeys, yKeys, scaleKeys, rotationKeys];
        var v = values();
        for (var i = 0; i < keyframableParameters.length; i++)
            updateFilter(keyframableParameters[i], v[i], buttons[i], null);
    }

    function setPlain(name, value) {
        if (!blockUpdate)
            filter.set(name, value);
    }

    function points() {
        var text = filter.get('points');
        return text ? text.split(';').filter(function (p) {
            return p.split(',').length === 2;
        }) : [];
    }

    keyframableParameters: ['progress', 'width', 'opacity', 'outline_width', 'offset_x', 'offset_y', 'scale', 'rotation']
    startValues: keyDefaults
    middleValues: keyDefaults
    endValues: keyDefaults
    width: 420
    height: layout.implicitHeight + 16
    Component.onCompleted: {
        if (filter.isNew) {
            filter.set('pattistudio:draw', 'points');
            filter.set('pattistudio:smoothing', 50);
            filter.savePreset(keyframableParameters.concat(['points', 'curved', 'style', 'color', 'glow', 'glow_color', 'outline_color', 'softness', 'dash_length', 'dash_gap', 'arrow', 'arrow_follow', 'arrow_size', 'arrow_color', 'arrow_style', 'progress_mode', 'duration', 'delay', 'hold', 'fade_in', 'fade_out', 'easing', 'direction']));
        }
        setControls();
    }

    GridLayout {
        id: layout

        columns: 4
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8

        Label {
            text: qsTr('Preset')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.Preset {
            Layout.columnSpan: 3
            parameters: root.keyframableParameters.concat(['curved', 'style', 'color', 'glow', 'glow_color', 'outline_color', 'softness', 'dash_length', 'dash_gap', 'arrow', 'arrow_follow', 'arrow_size', 'arrow_color', 'arrow_style', 'progress_mode', 'duration', 'delay', 'hold', 'fade_in', 'fade_out', 'easing', 'direction'])
            onBeforePresetLoaded: resetSimpleKeyframes()
            onPresetSelected: {
                setControls();
                initializeSimpleKeyframes();
            }
        }

        // ----- Route -----
        Label {
            text: qsTr('Route')
            font.bold: true
            Layout.columnSpan: 4
        }

        Label {
            text: qsTr('Draw')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: drawCombo

            Layout.columnSpan: 3
            implicitWidth: 220
            model: [qsTr('Points (click to add)'), qsTr('Freehand (drag to draw)')]
            onActivated: setPlain('pattistudio:draw', currentIndex === 1 ? 'freehand' : 'points')
        }

        Label {
            text: qsTr('Smoothing')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: smoothingSlider

            Layout.columnSpan: 2
            minimumValue: 0
            maximumValue: 100
            suffix: ' %'
            onValueChanged: setPlain('pattistudio:smoothing', value)
        }

        Item {}

        Label {}

        RowLayout {
            Layout.columnSpan: 3

            Shotcut.Button {
                text: qsTr('Remove last point')
                onClicked: {
                    var p = points();
                    p.pop();
                    filter.set('points', p.join(';'));
                }
            }

            Shotcut.Button {
                text: qsTr('Reverse')
                onClicked: filter.set('points', points().reverse().join(';'))
            }

            Shotcut.Button {
                text: qsTr('Clear')
                onClicked: filter.set('points', '')
            }
        }

        Label {
            text: qsTr('Shape')
            Layout.alignment: Qt.AlignRight
        }

        CheckBox {
            id: curvedCheck

            Layout.columnSpan: 3
            text: qsTr('Curved line through the points')
            onToggled: setPlain('curved', checked ? 1 : 0)
        }

        // ----- Look -----
        Label {
            text: qsTr('Look')
            font.bold: true
            Layout.columnSpan: 4
        }

        Label {
            text: qsTr('Line')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: styleCombo

            Layout.columnSpan: 3
            implicitWidth: 160
            model: [qsTr('Solid'), qsTr('Dashed'), qsTr('Dotted')]
            onActivated: setPlain('style', ['solid', 'dashed', 'dotted'][currentIndex])
        }

        Label {
            text: qsTr('Color')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ColorPicker {
            id: colorPicker

            Layout.columnSpan: 3
            alpha: true
            onValueChanged: setPlain('color', Qt.color(value))
        }

        Label {
            text: qsTr('Width')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: widthSlider

            minimumValue: 1
            maximumValue: 120
            decimals: 1
            suffix: ' px'
            onValueChanged: updateFilter('width', value, widthKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: widthSlider.value = 10
        }

        Shotcut.KeyframesButton {
            id: widthKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'width', widthSlider.value);
            }
        }

        Label {
            text: qsTr('Opacity')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: opacitySlider

            minimumValue: 0
            maximumValue: 100
            suffix: ' %'
            onValueChanged: updateFilter('opacity', value / 100, opacityKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: opacitySlider.value = 100
        }

        Shotcut.KeyframesButton {
            id: opacityKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'opacity', opacitySlider.value / 100);
            }
        }

        Label {
            text: qsTr('Glow')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: glowSlider

            Layout.columnSpan: 2
            minimumValue: 0
            maximumValue: 100
            onValueChanged: setPlain('glow', value)
        }

        Item {}

        Label {
            text: qsTr('Glow color')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ColorPicker {
            id: glowColorPicker

            Layout.columnSpan: 3
            alpha: true
            onValueChanged: setPlain('glow_color', Qt.color(value))
        }

        Label {
            text: qsTr('Outline color')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ColorPicker {
            id: outlineColorPicker

            Layout.columnSpan: 3
            alpha: true
            onValueChanged: setPlain('outline_color', Qt.color(value))
        }

        Label {
            text: qsTr('Outline width')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: outlineWidthSlider

            minimumValue: 0
            maximumValue: 40
            decimals: 1
            suffix: ' px'
            onValueChanged: updateFilter('outline_width', value, outlineWidthKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: outlineWidthSlider.value = 2
        }

        Shotcut.KeyframesButton {
            id: outlineWidthKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'outline_width', outlineWidthSlider.value);
            }
        }

        Label {
            text: qsTr('Softness')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: softnessSlider

            Layout.columnSpan: 2
            minimumValue: 0
            maximumValue: 100
            onValueChanged: setPlain('softness', value)
        }

        Item {}

        Label {
            text: qsTr('Dash length')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: dashLengthSlider

            Layout.columnSpan: 2
            minimumValue: 0.5
            maximumValue: 20
            decimals: 1
            suffix: qsTr(' × width')
            onValueChanged: setPlain('dash_length', value)
        }

        Item {}

        Label {
            text: qsTr('Dash gap')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: dashGapSlider

            Layout.columnSpan: 2
            minimumValue: 0.5
            maximumValue: 20
            decimals: 1
            suffix: qsTr(' × width')
            onValueChanged: setPlain('dash_gap', value)
        }

        Item {}

        // ----- Arrow -----
        Label {
            text: qsTr('Arrow')
            font.bold: true
            Layout.columnSpan: 4
        }

        Label {}

        CheckBox {
            id: arrowCheck

            Layout.columnSpan: 3
            text: qsTr('Arrow head at the end')
            onToggled: setPlain('arrow', checked ? 1 : 0)
        }

        Label {}

        CheckBox {
            id: followCheck

            Layout.columnSpan: 3
            text: qsTr('Arrow follows the line as it is drawn')
            onToggled: setPlain('arrow_follow', checked ? 1 : 0)
        }

        Label {
            text: qsTr('Arrow style')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: arrowStyleCombo

            Layout.columnSpan: 3
            implicitWidth: 160
            model: [qsTr('Triangle'), qsTr('Chevron'), qsTr('Dot')]
            onActivated: setPlain('arrow_style', ['triangle', 'chevron', 'circle'][currentIndex])
        }

        Label {
            text: qsTr('Arrow size')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: arrowSizeSlider

            Layout.columnSpan: 2
            minimumValue: 4
            maximumValue: 200
            suffix: ' px'
            onValueChanged: setPlain('arrow_size', value)
        }

        Item {}

        Label {
            text: qsTr('Arrow color')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ColorPicker {
            id: arrowColorPicker

            Layout.columnSpan: 3
            alpha: true
            onValueChanged: setPlain('arrow_color', Qt.color(value))
        }

        // ----- Animation -----
        Label {
            text: qsTr('Reveal animation')
            font.bold: true
            Layout.columnSpan: 4
        }

        Label {
            text: qsTr('Mode')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: modeCombo

            Layout.columnSpan: 3
            implicitWidth: 260
            model: [qsTr('Automatic (duration and easing)'), qsTr('Keyframes (Reveal progress)')]
            onActivated: {
                setPlain('progress_mode', currentIndex === 1 ? 'manual' : 'auto');
                enableControls(isSimpleKeyframesActive());
            }
        }

        Label {
            text: qsTr('Duration')
            Layout.alignment: Qt.AlignRight
        }

        SpinBox {
            id: durationSpin

            Layout.columnSpan: 3
            from: 0
            to: 6000
            stepSize: 1
            editable: true
            textFromValue: function (v) {
                return (v / 10).toFixed(1) + ' s';
            }
            valueFromText: function (t) {
                return Math.round(parseFloat(t) * 10);
            }
            onValueModified: setPlain('duration', value / 10)
        }

        Label {
            text: qsTr('Start delay')
            Layout.alignment: Qt.AlignRight
        }

        SpinBox {
            id: delaySpin

            Layout.columnSpan: 3
            from: 0
            to: 6000
            editable: true
            textFromValue: durationSpin.textFromValue
            valueFromText: durationSpin.valueFromText
            onValueModified: setPlain('delay', value / 10)
        }

        Label {
            text: qsTr('Easing')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: easingCombo

            Layout.columnSpan: 3
            implicitWidth: 160
            model: [qsTr('Linear'), qsTr('Ease in'), qsTr('Ease out'), qsTr('Ease in and out')]
            onActivated: setPlain('easing', ['linear', 'ease_in', 'ease_out', 'ease_in_out'][currentIndex])
        }

        Label {
            text: qsTr('Direction')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: directionCombo

            Layout.columnSpan: 3
            implicitWidth: 160
            model: [qsTr('First to last point'), qsTr('Last to first point')]
            onActivated: setPlain('direction', currentIndex === 1 ? 'reverse' : 'forward')
        }

        Label {
            text: qsTr('Hold')
            Layout.alignment: Qt.AlignRight
        }

        SpinBox {
            id: holdSpin

            Layout.columnSpan: 3
            from: 0
            to: 6000
            editable: true
            textFromValue: function (v) {
                return v === 0 ? qsTr('to the end') : (v / 10).toFixed(1) + ' s';
            }
            valueFromText: durationSpin.valueFromText
            onValueModified: setPlain('hold', value / 10)
        }

        Label {
            text: qsTr('Fade in')
            Layout.alignment: Qt.AlignRight
        }

        SpinBox {
            id: fadeInSpin

            Layout.columnSpan: 3
            from: 0
            to: 600
            editable: true
            textFromValue: durationSpin.textFromValue
            valueFromText: durationSpin.valueFromText
            onValueModified: setPlain('fade_in', value / 10)
        }

        Label {
            text: qsTr('Fade out')
            Layout.alignment: Qt.AlignRight
        }

        SpinBox {
            id: fadeOutSpin

            Layout.columnSpan: 3
            from: 0
            to: 600
            editable: true
            textFromValue: durationSpin.textFromValue
            valueFromText: durationSpin.valueFromText
            onValueModified: setPlain('fade_out', value / 10)
        }

        Label {
            text: qsTr('Reveal progress')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: progressSlider

            minimumValue: 0
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: updateFilter('progress', value, progressKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: progressSlider.value = 100
        }

        Shotcut.KeyframesButton {
            id: progressKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'progress', progressSlider.value);
            }
        }

        // ----- Transform -----
        Label {
            text: qsTr('Transform')
            font.bold: true
            Layout.columnSpan: 4
        }

        Label {
            text: qsTr('Position X')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: xSlider

            minimumValue: -100
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: updateFilter('offset_x', value / 100, xKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: xSlider.value = 0
        }

        Shotcut.KeyframesButton {
            id: xKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'offset_x', xSlider.value / 100);
            }
        }

        Label {
            text: qsTr('Position Y')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: ySlider

            minimumValue: -100
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: updateFilter('offset_y', value / 100, yKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: ySlider.value = 0
        }

        Shotcut.KeyframesButton {
            id: yKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'offset_y', ySlider.value / 100);
            }
        }

        Label {
            text: qsTr('Scale')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: scaleSlider

            minimumValue: 5
            maximumValue: 500
            suffix: ' %'
            onValueChanged: updateFilter('scale', value / 100, scaleKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: scaleSlider.value = 100
        }

        Shotcut.KeyframesButton {
            id: scaleKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'scale', scaleSlider.value / 100);
            }
        }

        Label {
            text: qsTr('Rotation')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: rotationSlider

            minimumValue: -360
            maximumValue: 360
            decimals: 1
            suffix: ' °'
            onValueChanged: updateFilter('rotation', value, rotationKeys, getPosition())
        }

        Shotcut.UndoButton {
            onClicked: rotationSlider.value = 0
        }

        Shotcut.KeyframesButton {
            id: rotationKeys

            onToggled: {
                enableControls(true);
                toggleKeyframes(checked, 'rotation', rotationSlider.value);
            }
        }

        Label {
            text: qsTr('Points: click on the player to add, drag to move, right-click a point to delete it, Ctrl+click on the line to insert one.')
            wrapMode: Text.WordWrap
            Layout.columnSpan: 4
            Layout.fillWidth: true
            opacity: 0.7
        }
    }

    Connections {
        function onChanged() {
            setControls();
        }

        function onInChanged() {
            updateSimpleKeyframes();
        }

        function onOutChanged() {
            updateSimpleKeyframes();
        }

        function onAnimateInChanged() {
            updateSimpleKeyframes();
        }

        function onAnimateOutChanged() {
            updateSimpleKeyframes();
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
