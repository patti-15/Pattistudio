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
    // FFmpeg alimiter takes linear gains; the UI shows decibels.
    function toDb(linear) {
        return 20 * Math.log(Math.max(linear, 0.000001)) / Math.LN10;
    }

    function fromDb(db) {
        return Math.pow(10, db / 20);
    }

    function setControls() {
        sliderInput.value = toDb(filter.getDouble('av.level_in'));
        sliderLimit.value = toDb(filter.getDouble('av.limit'));
        sliderRelease.value = filter.getDouble('av.release');
    }

    width: 350
    height: 150
    Component.onCompleted: {
        if (filter.isNew) {
            filter.set('av.level_in', 1);
            filter.set('av.limit', fromDb(-1));
            filter.set('av.attack', 5);
            filter.set('av.release', 50);
            filter.set('av.level', 0);
            filter.savePreset(preset.parameters);
        }
        setControls();
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: 8
        columns: 3

        Label {
            text: qsTr('Preset')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.Preset {
            id: preset

            parameters: ['av.level_in', 'av.limit', 'av.attack', 'av.release', 'av.level']
            Layout.columnSpan: 2
            onPresetSelected: setControls()
        }

        Label {
            text: qsTr('Input gain')
            Layout.alignment: Qt.AlignRight

            Shotcut.HoverTip {
                text: qsTr('Gain applied before limiting. Raise it to make quiet audio louder without clipping.')
            }
        }

        Shotcut.SliderSpinner {
            id: sliderInput

            minimumValue: -20
            maximumValue: 20
            suffix: ' dB'
            decimals: 1
            onValueChanged: filter.set('av.level_in', fromDb(value))
        }

        Shotcut.UndoButton {
            onClicked: sliderInput.value = 0
        }

        Label {
            text: qsTr('Limit')
            Layout.alignment: Qt.AlignRight

            Shotcut.HoverTip {
                text: qsTr('Highest allowed output peak.')
            }
        }

        Shotcut.SliderSpinner {
            id: sliderLimit

            minimumValue: -24
            maximumValue: 0
            suffix: ' dB'
            decimals: 1
            onValueChanged: filter.set('av.limit', fromDb(value))
        }

        Shotcut.UndoButton {
            onClicked: sliderLimit.value = -1
        }

        Label {
            text: qsTr('Release')
            Layout.alignment: Qt.AlignRight

            Shotcut.HoverTip {
                text: qsTr('How fast the gain recovers after a peak.')
            }
        }

        Shotcut.SliderSpinner {
            id: sliderRelease

            minimumValue: 1
            maximumValue: 1000
            suffix: ' ms'
            decimals: 0
            onValueChanged: filter.set('av.release', value)
        }

        Shotcut.UndoButton {
            onClicked: sliderRelease.value = 50
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
