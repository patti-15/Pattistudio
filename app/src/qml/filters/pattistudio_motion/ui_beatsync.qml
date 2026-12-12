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

// Zoom pulses on the beat of the music under the clip. Detect finds the
// tempo (BPM) and the first beat from all audio tracks; both can be set by hand.
Item {
    id: root

    readonly property var everyValues: [0.5, 1, 2, 4]

    function fps() {
        return profile.fps > 0 ? profile.fps : 25;
    }

    // Patti'studio: qtblend (fast between the pulses); affine in older projects.
    function rectKey() {
        return filter.get('mlt_service') === 'qtblend' ? 'rect' : 'transition.rect';
    }

    function rect(zoom) {
        const w = 100 * zoom;
        const x = -(w - 100) / 2;
        return x.toFixed(2) + '% ' + x.toFixed(2) + '% ' + w.toFixed(2) + '% ' + w.toFixed(2) + '% 1';
    }

    function build() {
        const s = strengthSlider.value / 100;
        const bpm = Math.max(30, bpmSpinner.value);
        const every = everyValues[everyCombo.currentIndex] || 1;
        const interval = 60 / bpm * every; // seconds between pulses
        const end = Math.max(1, filter.duration - 1);
        const peak = 1 + (styleCombo.currentIndex === 1 ? 0.2 : 0.1) * s;
        let offset = offsetSpinner.value % interval;
        if (offset < 0)
            offset += interval;
        const decay = Math.max(2, Math.round(interval * fps() * (styleCombo.currentIndex === 1 ? 0.35 : 0.7)));
        let keys = ['0=' + rect(1)];
        let last = 0;
        for (let k = 0; ; k++) {
            const f = Math.round((offset + k * interval) * fps());
            if (f > end)
                break;
            if (f - 1 > last)
                keys.push((f - 1) + '=' + rect(1));
            if (f > last || f === 0) {
                if (f === 0)
                    keys[0] = '0q=' + rect(peak);
                else
                    keys.push(f + 'q=' + rect(peak));
            }
            last = Math.min(end, f + decay);
            keys.push(last + '=' + rect(1));
        }
        if (last < end)
            keys.push(end + '=' + rect(1));
        filter.set(rectKey(), keys.join(';'));
        filter.set('pattistudio.strength', strengthSlider.value);
        filter.set('pattistudio.bpm', bpmSpinner.value);
        filter.set('pattistudio.every', everyCombo.currentIndex);
        filter.set('pattistudio.offset', offsetSpinner.value);
        filter.set('pattistudio.style', styleCombo.currentIndex);
    }

    function detect() {
        const beat = application.detectBeat();
        if (beat.bpm > 0) {
            bpmSpinner.value = beat.bpm;
            offsetSpinner.value = beat.offset;
            status.text = beat.ok ? qsTr('Found %1 BPM. Beats line up from %2 s.').arg(beat.bpm.toFixed(1)).arg(beat.offset.toFixed(2)) : qsTr('No clear beat found; %1 BPM is a guess. Set it by hand if it is off.').arg(beat.bpm.toFixed(1));
        } else {
            status.text = qsTr('No music found under this clip. Put the song on an audio track below it, or set BPM by hand.');
        }
        build();
    }

    width: 350
    height: 230
    Component.onCompleted: {
        if (filter.isNew && filter.get('mlt_service') === 'affine') {
            filter.set('transition.fill', 1);
            filter.set('transition.distort', 0);
            filter.set('transition.valign', 'middle');
            filter.set('transition.halign', 'center');
            filter.set('transition.threads', 0);
            filter.set('background', 'color:#00000000');
        }
        const saved = filter.getDouble('pattistudio.strength');
        strengthSlider.value = filter.isNew || saved <= 0 ? 40 : saved;
        bpmSpinner.value = filter.isNew || filter.getDouble('pattistudio.bpm') <= 0 ? 120 : filter.getDouble('pattistudio.bpm');
        everyCombo.currentIndex = filter.isNew ? 1 : filter.get('pattistudio.every') === '' ? 1 : parseInt(filter.get('pattistudio.every'));
        offsetSpinner.value = filter.isNew ? 0 : filter.getDouble('pattistudio.offset');
        styleCombo.currentIndex = filter.isNew ? 0 : parseInt(filter.get('pattistudio.style') || '0');
        if (filter.isNew)
            Qt.callLater(detect);
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: 8
        columns: 2

        Label {
            text: qsTr('Music')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.Button {
            text: qsTr('Detect Beat')
            Layout.fillWidth: true
            onClicked: root.detect()
            Shotcut.HoverTip {
                text: qsTr('Find the tempo and the beats of the music under this clip (all audio tracks)')
            }
        }

        Label {
            text: qsTr('Tempo')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: bpmSpinner

            minimumValue: 40
            maximumValue: 240
            decimals: 1
            stepSize: 0.5
            suffix: ' BPM'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Pulse every')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: everyCombo

            Layout.fillWidth: true
            model: [qsTr('Half beat'), qsTr('Beat'), qsTr('2 beats'), qsTr('Bar (4 beats)')]
            onActivated: buildTimer.restart()
        }

        Label {
            text: qsTr('Style')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.ComboBox {
            id: styleCombo

            Layout.fillWidth: true
            model: [qsTr('Soft pulse'), qsTr('Hard punch')]
            onActivated: buildTimer.restart()
        }

        Label {
            text: qsTr('Strength')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: strengthSlider

            minimumValue: 1
            maximumValue: 100
            suffix: ' %'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('First beat')
            Layout.alignment: Qt.AlignRight
        }

        Shotcut.SliderSpinner {
            id: offsetSpinner

            minimumValue: 0
            maximumValue: 4
            decimals: 2
            stepSize: 0.01
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            id: status

            Layout.columnSpan: 2
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: '#8a8a92'
            font.pointSize: 9
            text: qsTr('Pulses on the beat of your music. Put the song on an audio track, then press Detect Beat.')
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
}
