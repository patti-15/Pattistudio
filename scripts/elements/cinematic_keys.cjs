// SPDX-License-Identifier: GPL-3.0-or-later
// Sample the actual QML curves for offline browser movies and boundary tests.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const base = path.join(__dirname, '../../app/src/qml/filters/pattistudio_motion');
const qml = fs.readFileSync(path.join(base, 'PresetUi.qml'), 'utf8');
const scope = vm.createContext({});
for (const fn of ['rect', 'cinematicKeys']) {
    const start = qml.indexOf('function ' + fn + '(');
    assert.ok(start >= 0);
    vm.runInContext(qml.slice(start, qml.indexOf('\n    }', start) + 6), scope);
}
const output = {};
for (const id of ['GlideIn', 'GlideOut', 'SnapIn', 'SnapOut', 'Recoil']) {
    const kind = id.toLowerCase();
    const ui = fs.readFileSync(path.join(base, 'ui_' + kind + '.qml'), 'utf8');
    const meta = fs.readFileSync(path.join(base, 'meta_' + kind + '.qml'), 'utf8');
    assert.ok(meta.includes("objectName: 'pattistudio" + id + "'"));
    assert.ok(ui.includes("kind: '" + kind + "'") && qml.includes("case '" + kind + "':"));
    const seconds = Number(ui.match(/defaultSeconds: ([\d.]+)/)[1]);
    const strength = Number(ui.match(/defaultStrength: (\d+)/)[1]) / 100;
    for (const fps of [24, 30, 60]) {
        for (const last of [0, 1, 5, fps * 3 - 1]) {
            const n = Math.min(last, Math.round(fps * seconds));
            const keys = scope.cinematicKeys(kind, 1, n, last).split(';');
            assert.equal(keys.length, n + 1);
            const out = id.endsWith('Out');
            for (const [i, key] of keys.entries()) {
                const [frame, value] = key.split('=');
                assert.equal(Number(frame), i + (out ? last - n : 0));
                const [x,y,w,h,a] = value.split(' ').map(parseFloat);
                assert.ok(x <= 0 && y <= 0 && x+w >= 99.98 && y+h >= 99.98 && a === 1, key);
                if (n && i === (out ? 0 : n))
                    assert.ok(w === 100 && h === 100 && x === 0 && y === 0);
            }
        }
    }
    output['pattistudio' + id] = scope.cinematicKeys(kind, strength, Math.round(seconds * 24), 47);
}
console.log(JSON.stringify(output));
