#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Put heavy overlays on a smaller Lottie canvas.

MLT's glaxnimate producer draws an animation at the size of its canvas, and
for soft particles (smoke, light leaks, bokeh, fire glow) that drawing is
most of the preview cost. Scaled up on the timeline those shapes look the
same, so the original layers become one precomposition drawn on a canvas
WIDTH pixels wide. Running it again on a file it already shrank only
changes the width.

    python3 scripts/elements/shrink_canvas.py app/elements/overlays [name=width ...]
"""

import json
import sys
from pathlib import Path

# Overlays whose drawing is most of their preview cost, and the canvas width
# each keeps (measured with melt at 1080p: Smoke 95 -> 17 ms a frame, Light
# Leak 29 -> 11, Confetti 22 -> 13, Explosion 19 -> 15, Neon Border 26 -> 10).
# Soft glows go smallest; sharp pieces (confetti, lightning) keep more.
SOFT = {
    'Smoke': 640,
    'Light Leak': 640,
    'Bokeh Lights': 960,
    'Fire': 960,
    'Neon Border': 960,
    'Explosion': 1280,
    'Confetti': 1280,
    'Electric Border': 1280,
}
FULL = 'pattistudio-full'


def shrink(data, width):
    for asset in data.get('assets', []):
        if asset.get('id') == FULL:  # already shrunk: unwrap first
            data = dict(data, w=asset['w'], h=asset['h'], layers=asset['layers'],
                        assets=[a for a in data['assets'] if a.get('id') != FULL])
            break
    w, h = data['w'], data['h']
    if width >= w:
        return data
    scale = round(100 * width / w, 4)
    still = lambda v: {'a': 0, 'k': v}
    layer = {'ddd': 0, 'ind': 1, 'ty': 0, 'nm': 'canvas', 'refId': FULL, 'sr': 1,
             'ks': {'o': still(100), 'r': still(0), 'p': still([0, 0, 0]), 'a': still([0, 0, 0]),
                    's': still([scale, scale, 100])},
             'ao': 0, 'w': w, 'h': h, 'ip': data.get('ip', 0), 'op': data['op'], 'st': 0, 'bm': 0}
    assets = list(data.get('assets', [])) + [{'id': FULL, 'w': w, 'h': h, 'layers': data['layers']}]
    return dict(data, w=width, h=round(h * width / w), assets=assets, layers=[layer])


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else 'app/elements/overlays')
    todo = dict(SOFT)
    if len(sys.argv) > 2:
        todo = {}
        for arg in sys.argv[2:]:
            name, _, width = arg.partition('=')
            todo[name] = int(width) if width else SOFT[name]
    for name, width in todo.items():
        path = out / f'{name}.json'
        data = shrink(json.loads(path.read_text()), width)
        path.write_text(json.dumps(data, separators=(',', ':')))
        print(f'{name}: canvas {data["w"]}x{data["h"]}')


if __name__ == '__main__':
    main()
