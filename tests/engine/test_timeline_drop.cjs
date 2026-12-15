// EDIT-001. Exercise the actual QML JavaScript with scrolled track delegates.
const vm = require('node:vm');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const drops = [];
const row = y => ({mapToItem: () => ({y}), height: 60, snapDrop() {}});
const tracks = [row(12), null, row(72)];
const ctx = vm.createContext({
    root: {}, headerWidth: 80, settings: {timelineSnap: true},
    tracksFlickable: {mapToItem: () => ({y: 42}), contentX: 200, width: 800, height: 175},
    tracksRepeater: {count: tracks.length, itemAt: i => tracks[i]},
    scrollTimer: {start() {}, stop() {}}, multitrack: {scaleFactor: 2},
    dropTarget: {}, timeline: {handleDrop: (...args) => drops.push(args)}
});
vm.runInContext(fs.readFileSync(path.join(__dirname, '../../app/src/qml/views/timeline/Timeline.js'), 'utf8'), ctx);
assert.equal(ctx.dragging({x: 200, y: 50}, 12), true);
assert.equal(ctx.timeline.currentTrack, 0);
assert.equal(ctx.dragging({x: 260, y: 72}, NaN), true);
assert.equal(ctx.dropTarget.width, 0);
ctx.acceptDrop('sound');
assert.equal(ctx.dragging({x: 220, y: 20}, 30), false);
ctx.acceptDrop('stale');
assert.equal(ctx.dragging({x: 79, y: 80}, 30), false);
ctx.dragging({x: 180, y: 70}, 30);
ctx.dropTarget.x = -130;
ctx.acceptDrop('snapped');
ctx.tracksRepeater.count = 0;
ctx.dragging({x: 200, y: 100}, 30);
ctx.acceptDrop('empty');
assert.deepEqual(drops, [[2, 190, 'sound'], [0, 0, 'snapped'], [0, 0, 'empty']]);
console.log('PASS release hit testing, scroll, missing delegate, invalid area, snap and empty project');
