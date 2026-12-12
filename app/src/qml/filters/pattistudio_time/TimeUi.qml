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

// Patti'studio Speed Ramp, Freeze & Replay and Hit Stop. All write the time map of
// MLT's timeremap link from a few settings: for every output frame the
// speed is known, and the map holds the source time (seconds from the clip
// start) where the speed changes. The moment (anchor) is the playhead when
// the effect is added; "Use Playhead" moves it.
Item {
    id: root

    property string kind: 'ramp' // 'ramp', 'replay' or 'hitstop'

    function fps() {
        return profile.fps > 0 ? profile.fps : 25;
    }

    function playhead() {
        return Math.max(0, producer.position - (filter.in - producer.in));
    }

    function smooth(x) {
        x = Math.max(0, Math.min(1, x));
        return x * x * (3 - 2 * x);
    }

    // Speed (source seconds per output second) at output frame f.
    function speedAt(f, a) {
        const r = Math.max(1, rampSpinner.value * fps());
        if (kind === 'hitstop') {
            // Show the hit frame `hold` times, then go on at normal speed.
            // Frame f shows s[f], and s[f + 1] = s[f] + speed(f) / fps.
            const hold = Math.max(2, Math.round(holdSpinner.value));
            return (f >= a && f < a + hold - 1) ? 0 : 1;
        }
        if (kind === 'replay') {
            const freeze = Math.round(freezeSpinner.value * fps());
            const back = replaySpinner.value; // seconds replayed
            const rew = Math.round(0.4 * fps());
            const slow = slowSpinner.value / 100;
            const replay = Math.round(back / slow * fps());
            if (f < a)
                return 1;
            if (f < a + freeze)
                return 0;
            if (f < a + freeze + rew)
                return -back * fps() / rew;
            if (f < a + freeze + rew + replay)
                return slow;
            return 1;
        }
        const slow = slowSpinner.value / 100, fast = fastSpinner.value / 100;
        switch (styleCombo.currentIndex) {
        case 0: { // Slow-mo on the moment
            const len = Math.round(lengthSpinner.value * fps());
            const s0 = a - Math.round(0.15 * len), s1 = s0 + len;
            if (f < s0 - r || f >= s1 + r)
                return 1;
            if (f < s0)
                return 1 + (slow - 1) * smooth((f - (s0 - r)) / r);
            if (f < s1)
                return slow;
            return slow + (1 - slow) * smooth((f - s1) / r);
        }
        case 1: // Fast, then normal from the moment
            if (f < a - r)
                return fast;
            if (f < a)
                return fast + (1 - fast) * smooth((f - (a - r)) / r);
            return 1;
        default: // Normal, then fast from the moment
            if (f < a)
                return 1;
            if (f < a + r)
                return 1 + (fast - 1) * smooth((f - a) / r);
            return fast;
        }
    }

    function build() {
        const d = Math.max(2, filter.duration);
        const a = Math.max(0, Math.min(d - 1, filter.getDouble('pattistudio.anchor')));
        let s = [0];
        for (let f = 0; f < d - 1; f++)
            s.push(Math.max(0, s[f] + speedAt(f, a) / fps()));
        let keys = ['0=0'];
        for (let f = 1; f < d - 1; f++) {
            if (Math.abs(s[f + 1] - 2 * s[f] + s[f - 1]) > 1e-7)
                keys.push(f + '=' + s[f].toFixed(5));
        }
        keys.push((d - 1) + '=' + s[d - 1].toFixed(5));
        filter.set('map', keys.join(';'));
        filter.set('pattistudio.style', styleCombo.currentIndex);
        filter.set('pattistudio.slow', slowSpinner.value);
        filter.set('pattistudio.fast', fastSpinner.value);
        filter.set('pattistudio.length', lengthSpinner.value);
        filter.set('pattistudio.ramp', rampSpinner.value);
        filter.set('pattistudio.freeze', freezeSpinner.value);
        filter.set('pattistudio.replay', replaySpinner.value);
        filter.set('pattistudio.hold', holdSpinner.value);
    }

    function saved(name, fallback) {
        return filter.isNew || filter.get(name) === '' ? fallback : filter.getDouble(name);
    }

    width: 350
    height: kind === 'hitstop' ? 130 : kind === 'replay' ? 190 : 230
    Component.onCompleted: {
        if (filter.isNew) {
            filter.set('image_mode', 'nearest');
            filter.set('pitch', 0);
            filter.set('pattistudio.anchor', playhead());
        }
        styleCombo.currentIndex = saved('pattistudio.style', 0);
        slowSpinner.value = saved('pattistudio.slow', kind === 'replay' ? 50 : 30);
        fastSpinner.value = saved('pattistudio.fast', 300);
        lengthSpinner.value = saved('pattistudio.length', 1);
        rampSpinner.value = saved('pattistudio.ramp', 0.25);
        freezeSpinner.value = saved('pattistudio.freeze', 0.6);
        replaySpinner.value = saved('pattistudio.replay', 1.5);
        // About 0.13 s: 8 frames at 60 fps, 4 at 30 fps (a game-like hit).
        holdSpinner.value = saved('pattistudio.hold', Math.max(3, Math.round(0.13 * fps())));
        if (filter.isNew) {
            build();
            const freeze = freezeSpinner.value, lead = -0.15 * lengthSpinner.value;
            if (kind === 'hitstop')
                Qt.callLater(() => application.addTimelineSound('sounds/Impact Hit.flac', 0));
            else if (kind === 'replay')
                Qt.callLater(() => application.addTimelineSound('sounds/Rewind.flac', freeze));
            else if (styleCombo.currentIndex === 0)
                Qt.callLater(() => application.addTimelineSound('sounds/Slow Down.flac', lead));
        }
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: 8
        columns: 2

        Label {
            text: qsTr('Style')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'ramp'
        }

        ComboBox {
            id: styleCombo

            visible: root.kind === 'ramp'
            Layout.fillWidth: true
            model: [qsTr('Slow-mo on the moment'), qsTr('Fast, then normal at the moment'), qsTr('Normal, then fast from the moment')]
            onActivated: buildTimer.restart()
        }

        Label {
            text: root.kind === 'replay' ? qsTr('Replay speed') : qsTr('Slow speed')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'replay' || styleCombo.currentIndex === 0
        }

        Shotcut.SliderSpinner {
            id: slowSpinner

            visible: root.kind === 'replay' || styleCombo.currentIndex === 0
            minimumValue: 10
            maximumValue: 90
            suffix: ' %'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Fast speed')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'ramp' && styleCombo.currentIndex > 0
        }

        Shotcut.SliderSpinner {
            id: fastSpinner

            visible: root.kind === 'ramp' && styleCombo.currentIndex > 0
            minimumValue: 150
            maximumValue: 800
            suffix: ' %'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Slow-mo length')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'ramp' && styleCombo.currentIndex === 0
        }

        Shotcut.SliderSpinner {
            id: lengthSpinner

            visible: root.kind === 'ramp' && styleCombo.currentIndex === 0
            minimumValue: 0.2
            maximumValue: 4
            decimals: 1
            stepSize: 0.1
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Ramp')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'ramp'
        }

        Shotcut.SliderSpinner {
            id: rampSpinner

            visible: root.kind === 'ramp'
            minimumValue: 0.05
            maximumValue: 1
            decimals: 2
            stepSize: 0.05
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Freeze')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'replay'
        }

        Shotcut.SliderSpinner {
            id: freezeSpinner

            visible: root.kind === 'replay'
            minimumValue: 0
            maximumValue: 3
            decimals: 1
            stepSize: 0.1
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Replay the last')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'replay'
        }

        Shotcut.SliderSpinner {
            id: replaySpinner

            visible: root.kind === 'replay'
            minimumValue: 0.3
            maximumValue: 5
            decimals: 1
            stepSize: 0.1
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            text: qsTr('Hold')
            Layout.alignment: Qt.AlignRight
            visible: root.kind === 'hitstop'
        }

        Shotcut.SliderSpinner {
            id: holdSpinner

            visible: root.kind === 'hitstop'
            minimumValue: 2
            maximumValue: 30
            suffix: qsTr(' frames')
            onValueChanged: buildTimer.restart()
        }

        Button {
            Layout.columnSpan: 2
            text: qsTr('Use Playhead as the Moment')
            onClicked: {
                filter.set('pattistudio.anchor', root.playhead());
                root.build();
            }
        }

        Label {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: '#8a8a92'
            font.pointSize: 9
            text: root.kind === 'hitstop' ? qsTr('Freezes the picture for a few frames on the hit, like in fighting games, then plays on. The clip keeps its length.') : root.kind === 'replay' ? qsTr('Freezes at the moment, rewinds and plays the last seconds again in slow motion. The clip keeps its length: drag its end to the right to see the rest.') : qsTr('The clip keeps its length: slow motion pushes the end out, so drag the clip end to the right if needed.')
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
