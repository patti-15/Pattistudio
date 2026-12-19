#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Fire overlay (app/elements/overlays/Fire.json): a looping,
motion-graphics style fire drawn with Lottie shapes instead of particles
(the particle fire read as orange bubbles, owner feedback 2026-12-16):

  - three nested flame bodies (dark red outside, orange, a white-yellow
    core), each a smooth outline with licking tongues that rise, sway and
    fall back on their own rhythm; the loop closes seamlessly,
  - a warm glow at the base,
  - embers that float up and flicker.

    python3 scripts/elements/make_fire.py [out_dir]
"""
import json
import math
import os
import random
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(__file__))
from make_energy_ring import gradient_disc, keyed, layer, preview, rgb, static, transform  # noqa: E402
import make_energy_ring  # noqa: E402

W, H, FPS = 1920, 1080, 25
FRAMES = 75
BASE = H + 30
CX = W / 2


def catmull(points):
    """Closed smooth path through points: Lottie v/i/o tangents."""
    n = len(points)
    ins, outs = [], []
    for k in range(n):
        p0, p2 = points[k - 1], points[(k + 1) % n]
        tx, ty = (p2[0] - p0[0]) / 6, (p2[1] - p0[1]) / 6
        ins.append([-tx, -ty])
        outs.append([tx, ty])
    return {'c': True, 'v': [list(p) for p in points], 'i': ins, 'o': outs}


def tongues(rng, count, width, height):
    out = []
    for k in range(count):
        u = (k + 0.5) / count
        centre = 1 - abs(u - 0.5) * 2  # taller in the middle
        out.append({
            'x': (u - 0.5) * width,
            'h': height * (0.45 + 0.55 * centre ** 0.8) * rng.uniform(0.85, 1.1),
            'f1': rng.choice((1, 2, 3)), 'f2': rng.choice((3, 4, 5)),
            'p1': rng.uniform(0, 6.3), 'p2': rng.uniform(0, 6.3),
            'sway': rng.uniform(18, 40) * (0.6 + centre),
        })
    return out


def outline(spec, width, f):
    """The flame outline at frame f (whole cycles per loop, so it loops)."""
    a = 2 * math.pi * f / FRAMES
    pts = [(-width / 2 - 30, 0)]
    for k, t in enumerate(spec):
        h = t['h'] * (1 + 0.16 * math.sin(a * t['f1'] + t['p1']) + 0.07 * math.sin(a * t['f2'] + t['p2']))
        sway = t['sway'] * math.sin(a * t['f1'] + t['p1'] + 1.2)
        # The valley before each tongue, then its tip.
        if k:
            prev = spec[k - 1]
            vx = (prev['x'] + t['x']) / 2
            vh = min(prev['h'], t['h']) * (0.56 + 0.08 * math.sin(a * 2 + t['p2']))
            pts.append((vx, -vh))
        pts.append((t['x'] + sway, -h))
    pts.append((width / 2 + 30, 0))
    pts.append((width / 4, 40))
    pts.append((-width / 4, 40))
    return pts


def flame_body(name, rng, count, width, height, stops):
    spec = tongues(rng, count, width, height)
    keys = []
    for f in range(FRAMES + 1):
        keys.append({'t': f, 's': [catmull(outline(spec, width, f))]})
    for k in keys[:-1]:
        k['o'] = {'x': [0.5], 'y': [0.5]}
        k['i'] = {'x': [0.5], 'y': [0.5]}
    colors, alphas = [], []
    for offset, color, alpha in stops:
        colors += [offset] + rgb(color)[:3]
        alphas += [offset, alpha]
    shapes = [{'ty': 'gr', 'nm': name, 'it': [
        {'ty': 'sh', 'ks': {'a': 1, 'k': keys}},
        # Vertical gradient: hot at the base, cooler at the tips.
        {'ty': 'gf', 'o': static(100), 'r': 1, 't': 1, 's': static([0, 0]), 'e': static([0, -height * 1.25]),
         'g': {'p': len(stops), 'k': static(colors + alphas)}},
        transform(),
    ]}]
    out = layer(name, shapes, 0, FRAMES)
    out['ks']['p'] = static([CX, BASE, 0])
    return out


def embers(rng, count=36):
    shapes = []
    for i in range(count):
        born = rng.uniform(0, FRAMES)
        life = rng.uniform(30, 55)
        x0 = rng.gauss(0, 200)
        drift = rng.uniform(-140, 140)
        size = rng.uniform(12, 22)
        # Sample the ember's path every 3 frames, wrapping round the loop.
        pos, op = [], []
        for f in range(0, FRAMES + 1, 3):
            g = (f - born) % FRAMES
            t = g / life
            if t <= 1:
                x = x0 + drift * t + 30 * math.sin(t * 9 + i)
                y = -150 - 820 * t
                o = 100 * min(1, t * 5) * (1 - t) * (0.7 + 0.3 * math.sin(f * 1.3 + i))
            else:
                x, y, o = x0, -150, 0
            pos.append((f, [round(x, 1), round(y, 1)]))
            op.append((f, round(o, 1)))
        shapes.append({'ty': 'gr', 'nm': f'ember {i}', 'it': [
            {'ty': 'el', 'p': static([0, 0]), 's': static([size, size])},
            {'ty': 'gf', 'o': static(100), 'r': 1, 't': 2, 's': static([0, 0]), 'e': static([size / 2, 0]),
             'g': {'p': 3, 'k': static([0, 1, 0.95, 0.7, 0.4, 1, 0.6, 0.15, 1, 1, 0.4, 0.05,
                                        0, 1, 0.4, 0.9, 1, 0])}},
            {'ty': 'tr', 'p': keyed(pos, make_energy_ring.LINEAR), 'a': static([0, 0]),
             's': static([100, 100]), 'r': static(0), 'o': keyed(op, make_energy_ring.LINEAR)},
        ]})
    out = layer('Embers', shapes, 0, FRAMES)
    out['ks']['p'] = static([CX, BASE, 0])
    return out


def fire():
    rng = random.Random('Fire')
    glow = gradient_disc('Base glow', 0, FRAMES, 1500, 1500,
                         [(0, '#ff8a2a', 0.55), (0.45, '#ff5a14', 0.25), (1, '#ff3a0a', 0)], fade_from=1.0)
    glow['ks']['p'] = static([CX, BASE + 60, 0])
    glow['ks']['s'] = static([100, 55, 100])
    for item in glow['shapes'][0]['it']:
        if item['ty'] == 'gf':
            item['o'] = static(100)
    layers = [
        embers(rng),
        flame_body('Core', rng, 3, 320, 320,
                   [(0, '#fffbe6', 1), (0.55, '#ffe680', 0.95), (1, '#ffc23d', 0.0)]),
        flame_body('Middle', rng, 5, 580, 540,
                   [(0, '#ffd34d', 1), (0.5, '#ff9a1f', 0.95), (1, '#ff6a0a', 0.0)]),
        flame_body('Outer', rng, 6, 840, 760,
                   [(0, '#ff8a1a', 0.95), (0.45, '#f2470c', 0.9), (0.8, '#b0200a', 0.6), (1, '#7a1006', 0.0)]),
        flame_body('Halo', random.Random('Fire'), 6, 980, 860,
                   [(0, '#ff5a14', 0.45), (0.6, '#c2280a', 0.25), (1, '#7a1006', 0.0)]),
        glow,
    ]
    return {'v': '5.7.0', 'fr': FPS, 'ip': 0, 'op': FRAMES, 'w': W, 'h': H, 'nm': 'Fire',
            'ddd': 0, 'assets': [], 'layers': layers, 'markers': []}


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else 'app/elements/overlays')
    path = out / 'Fire.json'
    path.write_text(json.dumps(fire(), separators=(',', ':')))
    make_energy_ring.FRAMES = FRAMES
    if os.environ.get('DISPLAY'):
        preview(path, out / 'Fire.webp')
    print(f'Fire: {FRAMES} frames, {path.stat().st_size // 1024} KiB')


if __name__ == '__main__':
    main()
