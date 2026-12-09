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

// Patti'studio one-click motion effects (punch zoom, pulse, shake, flash,
// blur in/out, ...), the kind used in modern short-form edits. Each effect is
// a normal MLT filter whose keyframes are written from two settings:
// Strength and Duration. Change them here; the keyframes are rebuilt.
Item {
    id: root

    property string kind
    property bool usesDuration: true
    property real defaultStrength: 50
    property real defaultSeconds: 0.5

    function fps() {
        return profile.fps > 0 ? profile.fps : 25;
    }

    function rect(zoom, dx, dy) {
        const w = 100 * zoom;
        const x = -(w - 100) / 2 + dx;
        const y = -(w - 100) / 2 + dy;
        return x.toFixed(2) + '%/' + y.toFixed(2) + '%:' + w.toFixed(2) + '%x' + w.toFixed(2) + '%';
    }

    // Deterministic jitter in [-1, 1] so a shake looks the same every time.
    function jitter(i, seed) {
        const v = Math.sin(i * 12.9898 + seed * 78.233) * 43758.5453;
        return 2 * (v - Math.floor(v)) - 1;
    }

    function shake(frames, amplitude, decay) {
        let keys = [];
        for (let f = 0; f <= frames; f += 2) {
            const fall = decay ? Math.max(0, 1 - f / frames) : 1;
            const a = amplitude * fall;
            keys.push(f + '=' + rect(1 + 2 * amplitude / 100, a * jitter(f, 1), a * jitter(f, 2)));
        }
        if (decay)
            keys.push((frames + 2) + '=' + rect(1 + 2 * amplitude / 100, 0, 0));
        return keys.join(';');
    }

    function build() {
        const s = strengthSlider.value / 100;
        const n = Math.max(2, Math.round(secondsSpinner.value * fps()));
        const d = Math.max(n + 1, filter.duration);
        const end = d - 1;
        switch (kind) {
        case 'punch':
            filter.set('transition.rect', '0h=' + rect(1, 0, 0) + ';' + n + '=' + rect(1 + 0.35 * s, 0, 0));
            break;
        case 'pulse': {
            const peak = Math.max(1, Math.round(n * 0.35));
            filter.set('transition.rect', '0e=' + rect(1, 0, 0) + ';' + peak + 'b=' + rect(1 + 0.25 * s, 0, 0) + ';' + n + '=' + rect(1, 0, 0));
            break;
        }
        case 'zoomout':
            filter.set('transition.rect', '0h=' + rect(1 + 0.4 * s, 0, 0) + ';' + n + '=' + rect(1, 0, 0));
            break;
        case 'slowzoom':
            filter.set('transition.rect', '0=' + rect(1, 0, 0) + ';' + end + '=' + rect(1 + 0.25 * s, 0, 0));
            break;
        case 'shake':
            filter.set('transition.rect', shake(end, 4 * s, false));
            break;
        case 'impact':
            filter.set('transition.rect', shake(n, 6 * s, true));
            break;
        case 'flashin':
            filter.set('level', '0e=' + (1 + 4 * s).toFixed(2) + ';' + n + '=1');
            break;
        case 'flashout':
            filter.set('level', (end - n) + 'd=1;' + end + '=' + (1 + 4 * s).toFixed(2));
            break;
        case 'blurin':
            filter.set('0', '0e=' + (0.15 + 0.6 * s).toFixed(3) + ';' + n + '=0');
            break;
        case 'blurout':
            filter.set('0', (end - n) + 'd=0;' + end + '=' + (0.15 + 0.6 * s).toFixed(3));
            break;
        }
        filter.set('pattistudio.strength', strengthSlider.value);
        filter.set('pattistudio.seconds', secondsSpinner.value);
    }

    width: 350
    height: 110
    Component.onCompleted: {
        if (filter.isNew) {
            if (kind === 'blurin' || kind === 'blurout')
                filter.set('1', '0.99'); // IIR blur type: Gaussian
            if (filter.get('mlt_service') === 'affine') {
                filter.set('transition.fill', 1);
                filter.set('transition.distort', 0);
                filter.set('transition.valign', 'middle');
                filter.set('transition.halign', 'center');
                filter.set('transition.threads', 0);
                filter.set('background', 'color:#00000000');
            }
        }
        const savedStrength = filter.getDouble('pattistudio.strength');
        const savedSeconds = filter.getDouble('pattistudio.seconds');
        strengthSlider.value = filter.isNew || savedStrength <= 0 ? defaultStrength : savedStrength;
        secondsSpinner.value = filter.isNew || savedSeconds <= 0 ? defaultSeconds : savedSeconds;
        if (filter.isNew)
            build();
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: 8
        columns: 2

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
            text: qsTr('Duration')
            Layout.alignment: Qt.AlignRight
            visible: root.usesDuration
        }

        Shotcut.SliderSpinner {
            id: secondsSpinner

            visible: root.usesDuration
            minimumValue: 0.1
            maximumValue: 3
            decimals: 1
            stepSize: 0.1
            suffix: ' s'
            onValueChanged: buildTimer.restart()
        }

        Label {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: '#8a8a92'
            font.pointSize: 9
            text: root.usesDuration ? qsTr('Plays at the start or end of the clip. Trim the clip or the effect to move it.') : qsTr('Runs for the whole clip.')
        }

        Item {
            Layout.fillHeight: true
        }
    }

    Timer {
        id: buildTimer

        interval: 150
        onTriggered: if (strengthSlider.value > 0) root.build()
    }
}
