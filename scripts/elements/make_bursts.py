#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes Sparks Burst and Fireworks (app/elements/overlays) with Lottie
shapes in the style of Fire, Explosion and Energy Ring: crisp streaks that
run along curved paths (trim paths) with a glow behind them, instead of
particle dots (owner feedback 2026-12-16):

  - Sparks Burst: a hot flash, ~50 sparks that fly out, arc down under
    gravity and cool from white-yellow to orange, and glowing embers.
  - Fireworks: five shells rise on a trail and burst one after another,
    each into a ring of curved, drooping star trails with a flash and a
    glow, then twinkling sparkles.

    python3 scripts/elements/make_bursts.py [out_dir] [name...]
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


def place(lay, x, y):
    lay['ks']['p'] = static([x, y, 0])
    return lay


def arc(x0, y0, ang, reach, droop):
    """A curved path from (x0, y0) along ang that falls by droop at its end."""
    x1, y1 = x0 + math.cos(ang) * reach, y0 + math.sin(ang) * reach + droop
    cx, cy = x0 + math.cos(ang) * reach * 0.6, y0 + math.sin(ang) * reach * 0.6
    return {'c': False, 'v': [[x0, y0], [x1, y1]],
            'i': [[0, 0], [(cx - x1) * 0.6, (cy - y1) * 0.6]],
            'o': [[(cx - x0) * 0.6, (cy - y0) * 0.6], [0, 0]]}


def trail(path, born, end, length, width, color, glow=None, opacity=100):
    """A streak running along path between born and end: a bright core and,
    optionally, a wider faint glow stroke behind it."""
    items = [{'ty': 'sh', 'ks': static(path)},
             {'ty': 'tm', 'm': 1, 'o': static(0),
              's': keyed([(born, 0), (end, 100 - length * 0.4)], er.EASE_OUT),
              'e': keyed([(born, length), (end, 100)], er.EASE_OUT)}]
    fade = keyed([(born, opacity), (born + (end - born) * 0.6, opacity * 0.85), (end, 0)], LINEAR)
    if glow:
        items.append({'ty': 'st', 'c': static(glow), 'lc': 2, 'lj': 2,
                      'o': keyed([(born, 35), (end, 0)], LINEAR),
                      'w': keyed([(born, width * 3.2), (end, width)])})
    items.append({'ty': 'st', 'c': static(color), 'lc': 2, 'lj': 2, 'o': fade,
                  'w': keyed([(born, width), (end, width * 0.3)])})
    items.append({'ty': 'tr', 'p': static([0, 0]), 'a': static([0, 0]), 's': static([100, 100]),
                  'r': static(0), 'o': static(100)})
    return {'ty': 'gr', 'nm': 'trail', 'it': items}


def dots(items, born, end, color, size):
    """Glowing dots (embers, sparkles): items are (x, y, x1, y1, delay, phase)."""
    shapes = []
    for x, y, x1, y1, delay, ph in items:
        b = born + delay
        op = [(b, 0), (b + 2, 100)]
        for f in range(b + 4, end, 3):
            op.append((f, round(100 * (1 - (f - b) / (end - b)) * (0.55 + 0.45 * math.sin(f * 1.9 + ph)), 1)))
        op.append((end, 0))
        shapes.append({'ty': 'gr', 'nm': 'dot', 'it': [
            {'ty': 'el', 'p': static([0, 0]), 's': static([size, size])},
            {'ty': 'gf', 'o': static(100), 'r': 1, 't': 2, 's': static([0, 0]), 'e': static([size / 2, 0]),
             'g': {'p': 3, 'k': static([0, 1, 1, 0.92, 0.35] + rgb(color)[:3]
                                       + [1] + rgb(color)[:3] + [0, 1, 0.35, 0.9, 1, 0])}},
            {'ty': 'tr', 'p': keyed([(b, [x, y]), (end, [x1, y1])], er.EASE_OUT), 'a': static([0, 0]),
             's': static([100, 100]), 'r': static(0), 'o': keyed(op, LINEAR)},
        ]})
    return shapes


def sparks_burst():
    frames = 50
    rng = random.Random('Sparks Burst')
    cx, cy = W / 2, H / 2
    trails = []
    for i in range(52):
        ang = rng.uniform(0, 2 * math.pi)
        reach = rng.uniform(380, 900)
        born = rng.choice((0, 0, 1, 2))
        end = born + rng.randint(16, 30)
        hot = rng.random() < 0.5
        trails.append(trail(arc(0, 0, ang, reach, rng.uniform(120, 380)), born, end,
                            rng.uniform(10, 20), rng.uniform(6, 10),
                            rgb('#fff3c4' if hot else '#ffb340'), glow=rgb('#ff7a1a')))
    embers = [(math.cos(a) * 30, math.sin(a) * 30, math.cos(a) * r, math.sin(a) * r * 0.7 + 240,
               rng.randint(2, 8), rng.uniform(0, 6))
              for a, r in ((rng.uniform(0, 6.3), rng.uniform(150, 420)) for _ in range(22))]
    layers = [
        place(layer('Sparks', trails, 0, frames), cx, cy),
        place(layer('Embers', dots(embers, 0, frames - 1, '#ff8a2a', 22), 0, frames), cx, cy),
        place(gradient_disc('Flash', 0, 8, 200, 900,
                            [(0, '#fffbe6', 1), (0.3, '#ffd27a', 0.8), (1, '#ff7a1a', 0)], fade_from=0.2),
              cx, cy),
    ]
    return frames, layers


def fireworks():
    frames = 100
    rng = random.Random('Fireworks')
    colors = ['#ff4d5e', '#4dc4ff', '#ffd23f', '#b47dff', '#4dff8f']
    layers = []
    for b in range(5):
        x, y = rng.uniform(W * 0.2, W * 0.8), rng.uniform(H * 0.2, H * 0.42)
        start = b * 16 + rng.randint(0, 4)
        rise = 13
        burst = start + rise
        col = colors[b % len(colors)]
        # The rising shell: a short trail up from below the frame.
        up = {'c': False, 'v': [[0, H + 40 - y], [0, 0]], 'i': [[0, 0], [0, 0]], 'o': [[0, 0], [0, 0]]}
        layers.append(place(layer(f'Shell {b}', [trail(up, start, burst, 14, 7, rgb('#ffe0a0'))],
                                  start, burst + 1), x, y))
        stars = []
        count = 40
        for k in range(count):
            ang = 2 * math.pi * k / count + rng.uniform(-0.03, 0.03)
            reach = rng.uniform(380, 480)
            end = burst + rng.randint(28, 36)
            stars.append(trail(arc(0, 0, ang, reach, rng.uniform(110, 180)), burst, end, 34, 8,
                               rgb(col), glow=rgb(col)))
        layers.append(place(layer(f'Burst {b}', stars, burst, min(frames, burst + 37)), x, y))
        sparkles = [(math.cos(a) * r * 0.8, math.sin(a) * r * 0.8, math.cos(a) * r, math.sin(a) * r + 170,
                     rng.randint(14, 22), rng.uniform(0, 6))
                    for a, r in ((rng.uniform(0, 6.3), rng.uniform(200, 380)) for _ in range(16))]
        end = min(frames - 1, burst + 44)
        layers.append(place(layer(f'Sparkles {b}', dots(sparkles, burst, end, col, 16), burst, end + 1), x, y))
        layers.append(place(gradient_disc(f'Flash {b}', burst, burst + 9, 120, 760,
                                          [(0, '#ffffff', 1), (0.3, col, 0.55), (1, col, 0)], fade_from=0.2),
                            x, y))
    return frames, layers


EFFECTS = {'Sparks Burst': sparks_burst, 'Fireworks': fireworks}


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else 'app/elements/overlays')
    only = set(sys.argv[2:])
    for name, make in EFFECTS.items():
        if only and name not in only:
            continue
        frames, layers = make()
        data = {'v': '5.7.0', 'fr': FPS, 'ip': 0, 'op': frames, 'w': W, 'h': H, 'nm': name,
                'ddd': 0, 'assets': [], 'layers': layers, 'markers': []}
        path = out / f'{name}.json'
        path.write_text(json.dumps(data, separators=(',', ':')))
        er.FRAMES = frames
        if os.environ.get('DISPLAY'):
            er.preview(path, out / f'{name}.webp')
        print(f'{name}: {frames} frames, {path.stat().st_size // 1024} KiB')


if __name__ == '__main__':
    main()
