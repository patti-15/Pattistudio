#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Explosion overlay (app/elements/overlays/Explosion.json) in a
motion-graphics style with Lottie shapes, to match Fire and Energy Ring (the
particle explosion was a soft orange blur, owner feedback 2026-12-16):

  - a white star-burst flash and a shock ring,
  - a fireball of three nested clouds (yellow inside orange inside red) that
    swell out; the hot layers burn away from the inside out,
  - the red cloud turns into dark smoke that rolls up and thins out,
  - sparks that shoot out along rays.

    python3 scripts/elements/make_explosion.py [out_dir]
"""
import json
import math
import os
import random
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(__file__))
import make_energy_ring as er  # noqa: E402
from make_energy_ring import LINEAR, gradient_disc, keyed, layer, rgb, static  # noqa: E402

W, H, FPS = 1920, 1080, 25
FRAMES = 60
CX, CY = W / 2, H * 0.55
EASE_OUT = er.EASE_OUT


def at_centre(lay, y=CY):
    lay['ks']['p'] = static([CX, y, 0])
    return lay


def star(points=12, outer=1.0, inner=0.42):
    v = []
    for k in range(points * 2):
        r = outer if k % 2 == 0 else inner
        a = math.pi * k / points - math.pi / 2
        v.append([round(math.cos(a) * r * 100, 2), round(math.sin(a) * r * 100, 2)])
    return {'c': True, 'v': v, 'i': [[0, 0]] * len(v), 'o': [[0, 0]] * len(v)}


def flash():
    shapes = [{'ty': 'gr', 'nm': 'burst', 'it': [
        {'ty': 'sh', 'ks': static(star())},
        {'ty': 'fl', 'c': static(rgb('#fff6d8')), 'o': static(100), 'r': 1},
        {'ty': 'tr', 'p': static([0, 0]), 'a': static([0, 0]),
         's': keyed([(0, [60, 60]), (3, [520, 520]), (7, [700, 700])]),
         'r': keyed([(0, 0), (7, 18)], LINEAR), 'o': keyed([(0, 100), (3, 100), (7, 0)], LINEAR)},
    ]}]
    return at_centre(layer('Flash', shapes, 0, 8))


def cloud(name, rng, puffs, radius, size, color, grow, hold, burn, darken=None):
    """A cloud of overlapping circles with one fill. It swells from 20 % to
    full size by `grow`, holds, then shrinks to nothing between hold and
    burn (burning away). darken: (from, to, colour) crossfades the fill."""
    items = []
    for k in range(puffs):
        a = 2 * math.pi * k / puffs + rng.uniform(-0.25, 0.25)
        r = radius * rng.uniform(0.55, 1.0)
        d = size * rng.uniform(0.75, 1.15)
        drift = rng.uniform(0.15, 0.35)
        p0 = [math.cos(a) * r, math.sin(a) * r * 0.8]
        p1 = [p0[0] * (1 + drift), p0[1] * (1 + drift) - 30]
        items.append({'ty': 'el', 'p': keyed([(0, p0), (burn, p1)], LINEAR), 's': static([d, d])})
    items.append({'ty': 'el', 'p': static([0, 0]), 's': static([size * 1.3, size * 1.3])})
    if darken:
        start, end, dark = darken
        fill_c = keyed([(start, rgb(color)), (end, rgb(dark))], LINEAR)
    else:
        fill_c = static(rgb(color))
    items.append({'ty': 'fl', 'c': fill_c, 'o': static(100), 'r': 1})
    items.append({'ty': 'tr', 'p': static([0, 0]), 'a': static([0, 0]),
                  's': keyed([(0, [20, 20]), (grow, [100, 100]), (hold, [108, 108]), (burn, [0, 0])]),
                  'r': static(0), 'o': static(100)})
    return at_centre(layer(name, [{'ty': 'gr', 'nm': name, 'it': items}], 0, burn + 1))


def smoke(rng):
    items = []
    for k in range(9):
        a = 2 * math.pi * k / 9 + rng.uniform(-0.3, 0.3)
        r = rng.uniform(90, 200)
        d = rng.uniform(230, 330)
        p0 = [math.cos(a) * r, math.sin(a) * r * 0.7]
        p1 = [p0[0] * 1.6, p0[1] * 1.4 - 120]
        items.append({'ty': 'el', 'p': keyed([(8, p0), (FRAMES - 1, p1)], LINEAR), 's': static([d, d])})
    items.append({'ty': 'fl', 'c': keyed([(8, rgb('#5a2a1c')), (26, rgb('#2e2a2a'))], LINEAR),
                  'o': static(100), 'r': 1})
    items.append({'ty': 'tr', 'p': keyed([(8, [0, 0]), (FRAMES - 1, [0, -280])]), 'a': static([0, 0]),
                  's': keyed([(8, [60, 60]), (FRAMES - 1, [150, 150])]), 'r': static(0),
                  'o': keyed([(8, 0), (14, 85), (36, 70), (FRAMES - 1, 0)], LINEAR)})
    return at_centre(layer('Smoke', [{'ty': 'gr', 'nm': 'smoke', 'it': items}], 8, FRAMES))


def sparks(rng, count=34):
    shapes = []
    for i in range(count):
        a = 2 * math.pi * i / count + rng.uniform(-0.08, 0.08)
        r0, r1 = rng.uniform(60, 140), rng.uniform(560, 980)
        x0, y0 = math.cos(a) * r0, math.sin(a) * r0
        x1, y1 = math.cos(a) * r1, math.sin(a) * r1 + rng.uniform(40, 160)
        mx, my = math.cos(a) * (r0 + r1) / 2, math.sin(a) * (r0 + r1) / 2
        born = rng.choice((1, 1, 2, 3))
        end = born + rng.randint(14, 22)
        length = rng.uniform(8, 14)
        color = rgb(rng.choice(('#fff2b0', '#ffc845', '#ff8a2a')))
        shapes.append({'ty': 'gr', 'nm': f'spark {i}', 'it': [
            {'ty': 'sh', 'ks': static({'c': False, 'v': [[x0, y0], [x1, y1]],
                                       'i': [[0, 0], [(mx - x1) * 0.5, (my - y1) * 0.5 - 60]],
                                       'o': [[(mx - x0) * 0.5, (my - y0) * 0.5], [0, 0]]})},
            {'ty': 'tm', 'm': 1, 'o': static(0),
             's': keyed([(born, 0), (end, 100 - length * 0.3)]),
             'e': keyed([(born, length), (end, 100)])},
            {'ty': 'st', 'c': static(color), 'lc': 2, 'lj': 2,
             'o': keyed([(born, 100), (born + (end - born) * 0.6, 85), (end, 0)], LINEAR),
             'w': keyed([(born, rng.uniform(8, 12)), (end, 2)])},
            {'ty': 'tr', 'p': static([0, 0]), 'a': static([0, 0]), 's': static([100, 100]),
             'r': static(0), 'o': static(100)},
        ]})
    return at_centre(layer('Sparks', shapes, 0, FRAMES))


def explosion():
    rng = random.Random('Explosion')
    ring = at_centre(gradient_disc('Shock ring', 1, 16, 200, 2000,
                                   [(0, '#ffb347', 0), (0.7, '#ffb347', 0), (0.9, '#ffd98a', 0.5),
                                    (0.97, '#ffffff', 0.9), (1, '#ffb347', 0)]))
    glow = at_centre(gradient_disc('Glow', 0, 22, 600, 1500,
                                   [(0, '#ffd27a', 0.7), (0.5, '#ff7a1a', 0.3), (1, '#ff4a0a', 0)],
                                   fade_from=0.3))
    layers = [
        sparks(rng),
        flash(),
        cloud('Core', rng, 6, 60, 150, '#fffbe0', 5, 9, 20),
        cloud('Hot', rng, 7, 110, 230, '#ffd23f', 6, 11, 27),
        cloud('Fire', rng, 8, 170, 300, '#ff7a1a', 7, 14, 36),
        cloud('Outer', rng, 9, 220, 360, '#d8320c', 8, 20, 50, darken=(14, 34, '#3a2a26')),
        smoke(rng),
        ring,
        glow,
    ]
    return {'v': '5.7.0', 'fr': FPS, 'ip': 0, 'op': FRAMES, 'w': W, 'h': H, 'nm': 'Explosion',
            'ddd': 0, 'assets': [], 'layers': layers, 'markers': []}


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else 'app/elements/overlays')
    path = out / 'Explosion.json'
    path.write_text(json.dumps(explosion(), separators=(',', ':')))
    er.FRAMES = FRAMES
    if os.environ.get('DISPLAY'):
        er.preview(path, out / 'Explosion.webp')
    print(f'Explosion: {FRAMES} frames, {path.stat().st_size // 1024} KiB')


if __name__ == '__main__':
    main()
