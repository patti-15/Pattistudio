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
    property string hint

    function fps() {
        return profile.fps > 0 ? profile.fps : 25;
    }

    // Patti'studio: zooms and shakes use qtblend, which costs nothing on the
    // frames where the picture is untouched (affine redraws every frame).
    // Effects saved with affine keep working: the key follows the service.
    function rectKey() {
        return filter.get('mlt_service') === 'qtblend' ? 'rect' : 'transition.rect';
    }

    // The opacity (last value) is required: qtblend draws nothing without it.
    function rect(zoom, dx, dy) {
        const w = 100 * zoom;
        const x = -(w - 100) / 2 + dx;
        const y = -(w - 100) / 2 + dy;
        return x.toFixed(2) + '% ' + y.toFixed(2) + '% ' + w.toFixed(2) + '% ' + w.toFixed(2) + '% 1';
    }

    // Deterministic jitter in [-1, 1] so a shake looks the same every time.
    function jitter(i, seed) {
        const v = Math.sin(i * 12.9898 + seed * 78.233) * 43758.5453;
        return 2 * (v - Math.floor(v)) - 1;
    }

    function shake(frames, amplitude, decay, end) {
        let keys = [];
        // Reserve a recovery tail even when the requested impact exceeds the clip.
        const settle = decay ? Math.min(end, frames + 2 + Math.max(6, Math.round(frames / 2))) : end;
        if (decay)
            frames = Math.max(1, Math.min(frames, Math.floor(settle * 2 / 3)));
        for (let f = 0; f <= frames; f += 2) {
            const fall = decay ? Math.max(0, 1 - f / frames) : 1;
            const a = amplitude * fall;
            keys.push(f + '=' + rect(1 + 2 * amplitude / 100, a * jitter(f, 1), a * jitter(f, 2)));
        }
        if (decay) {
            // Settle back to the untouched picture (it stayed zoomed in for
            // the rest of the clip).
            if (frames + 2 < settle)
                keys.push((frames + 2) + 'h=' + rect(1 + 2 * amplitude / 100, 0, 0));
            keys.push(settle + '=' + rect(1, 0, 0));
        }
        return keys.join(';');
    }

    // Patti'studio: same calibration as make_looks.iir_sigma, up to the
    // slider maximum of 0.75. Ease the original amount before conversion.
    function blurKeys(strength, frames, end, outgoing) {
        const sigma = [0, 0.8, 1.2, 1.6, 2, 2.5, 3, 4, 5.5, 7, 9, 11.5, 15, 19, 25, 32];
        const keys = [];
        const count = Math.min(frames, end);
        for (let i = 0; i <= count; ++i) {
            const t = count ? (outgoing ? i : count - i) / count : 0;
            const x = (3 + 12 * strength) * t * t;
            const j = Math.min(14, Math.floor(x));
            const value = sigma[j] + (sigma[j + 1] - sigma[j]) * (x - j);
            keys.push((outgoing ? end - count + i : i) + '=' + value.toFixed(2));
        }
        return keys.join(';');
    }

    // Patti'studio: sample only the active span. Every pose covers the
    // canvas, including the rebound and interpolation between samples.
    function cinematicKeys(style, strength, frames, last) {
        const outgoing = style.endsWith('out');
        const start = outgoing ? last - frames : 0;
        const sign = outgoing ? -1 : 1;
        const keys = [];
        for (let i = 0; i <= frames; ++i) {
            const p = frames ? i / frames : 0;
            const u = outgoing ? p : 1 - p;
            let zoom, dx, dy;
            if (style === 'recoil') {
                const kick = Math.pow(1 - p, 3);
                const phase = 4.5 * Math.PI * p;
                zoom = 0.26 * kick;
                dx = 6 * kick * Math.sin(phase);
                dy = 9 * kick * Math.cos(phase);
            } else if (style.startsWith('glide')) {
                const drift = u * u * (2 - u);
                zoom = 0.42 * drift;
                dx = sign * 18 * drift;
                dy = -sign * 4 * Math.sin(Math.PI * drift);
            } else {
                const bounce = Math.sin(2 * Math.PI * u);
                zoom = 0.69 * Math.pow(u, 5) + 0.09 * bounce * bounce;
                dx = 0;
                dy = sign * 3 * bounce * Math.abs(bounce);
            }
            keys.push((start + i) + '=' + rect(1 + zoom * strength, dx * strength, dy * strength));
        }
        return keys.join(';');
    }

    function build() {
        const s = strengthSlider.value / 100;
        const end = Math.max(1, filter.duration - 1);
        const n = Math.min(end, Math.max(2, Math.round(secondsSpinner.value * fps())));
        switch (kind) {
        case 'glidein':
        case 'glideout':
        case 'snapin':
        case 'snapout':
        case 'recoil': {
            const last = Math.max(0, filter.duration - 1);
            filter.set(rectKey(), cinematicKeys(kind, s, Math.min(n, last), last));
            break;
        }
        case 'punch':
            filter.set(rectKey(), '0h=' + rect(1, 0, 0) + ';' + n + '=' + rect(1 + 0.35 * s, 0, 0));
            break;
        case 'pulse': {
            if (n < 2) {
                filter.set(rectKey(), rect(1, 0, 0));
                break;
            }
            const peak = Math.max(1, Math.round(n * 0.35));
            filter.set(rectKey(), '0e=' + rect(1, 0, 0) + ';' + peak + 'b=' + rect(1 + 0.25 * s, 0, 0) + ';' + n + '=' + rect(1, 0, 0));
            break;
        }
        case 'zoomout':
            filter.set(rectKey(), '0h=' + rect(1 + 0.4 * s, 0, 0) + ';' + n + '=' + rect(1, 0, 0));
            break;
        case 'slowzoom':
            filter.set(rectKey(), '0=' + rect(1, 0, 0) + ';' + end + '=' + rect(1 + 0.25 * s, 0, 0));
            break;
        case 'shake':
            filter.set(rectKey(), shake(end, 4 * s, false, end));
            break;
        case 'impact':
            filter.set(rectKey(), shake(n, 6 * s, true, end));
            break;
        case 'beatloop': {
            // A pulse every Duration seconds, for the whole clip.
            let keys = [];
            const half = Math.max(1, Math.round(n * 0.3));
            let f = 0;
            for (; n >= 2 && f + n <= end; f += n) {
                keys.push(f + 'e=' + rect(1, 0, 0));
                keys.push((f + half) + 'b=' + rect(1 + 0.12 * s, 0, 0));
            }
            // End the last pulse on beat, even when a partial beat remains.
            keys.push(f + '=' + rect(1, 0, 0));
            filter.set(rectKey(), keys.join(';'));
            break;
        }
        case 'spin':
            filter.set(rectKey(), '0h=' + rect(1 - 0.5 * s, 0, 0) + ';' + n + '=' + rect(1, 0, 0));
            filter.set('transition.fix_rotate_x', '0h=' + (-180 * s).toFixed(1) + ';' + n + '=0');
            break;
        case 'swing': {
            // Gentle back-and-forth tilt for the whole clip, zoomed in to hide the corners.
            let keys = [];
            const period = Math.max(4, n * 2);
            for (let f = 0, i = 0; f <= end; f += period / 2, i++)
                keys.push(Math.round(f) + 'c=' + ((i % 2 ? -1 : 1) * 4 * s).toFixed(2));
            filter.set(rectKey(), rect(1 + 0.12 * s, 0, 0));
            filter.set('transition.fix_rotate_x', keys.join(';'));
            break;
        }
        case 'bars': {
            // Cinematic black bars that slide in at the start.
            const W = profile.width, H = profile.height;
            const bar = Math.round(H * (0.04 + 0.12 * s));
            filter.set('rect', '0h=0 0 ' + W + ' ' + H + ';' + n + '=0 ' + bar + ' ' + W + ' ' + (H - 2 * bar));
            break;
        }
        case 'flashin':
            filter.set('level', '0e=' + (1 + 4 * s).toFixed(2) + ';' + n + '=1');
            break;
        case 'flashout':
            filter.set('level', (end - n) + 'd=1;' + end + '=' + (1 + 4 * s).toFixed(2));
            break;
        case 'blurin':
        case 'blurout':
            if (filter.get('mlt_service') === 'avfilter.gblur') {
                const keys = blurKeys(s, n, Math.max(0, filter.duration - 1), kind === 'blurout');
                filter.set('av.sigma', keys);
                filter.set('av.sigmaV', keys);
            } else if (kind === 'blurin') {
                // Keep existing projects on their original IIR service.
                filter.set('0', '0e=' + (0.15 + 0.6 * s).toFixed(3) + ';' + n + '=0');
            } else {
                filter.set('0', (end - n) + 'd=0;' + end + '=' + (0.15 + 0.6 * s).toFixed(3));
            }
            break;
        }
        filter.set('pattistudio.strength', strengthSlider.value);
        filter.set('pattistudio.seconds', secondsSpinner.value);
    }

    width: 350
    height: 110
    Component.onCompleted: {
        if (filter.isNew) {
            if (kind === 'bars') {
                filter.set('color', '#ff000000');
                filter.set('radius', 0);
            }
            if (filter.get('mlt_service') === 'frei0r.IIRblur')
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
        // Loading the controls must not overwrite saved keys or queue a second build.
        buildTimer.stop();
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
            text: root.hint ? root.hint : root.usesDuration ? qsTr('Plays at the start or end of the clip. Trim the clip or the effect to move it.') : qsTr('Runs for the whole clip.')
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
