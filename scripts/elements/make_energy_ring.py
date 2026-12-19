#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Energy Ring overlay (app/elements/overlays/Energy Ring.json):
a shockwave that bursts out from the centre of the frame, drawn with real
Lottie shapes instead of particles (the particle version was a ring of soft
dots that read as beads, owner feedback 2026-12-16):

  - a white core flash fading into a blue halo,
  - the main shock ring: a bright white edge with a soft cyan glow inside
    it (a radial gradient), racing out and slowing down (ease-out),
  - a second, slower blue ring and a thin violet ring behind it,
  - sparks: short streaks that shoot out along rays and fade.

The preview (.webp) is rendered from the JSON with melt (glaxnimate), over a
dark background, so it shows what the editor draws.

    python3 scripts/elements/make_energy_ring.py [out_dir]
"""
import json
import math
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

W, H, FPS = 1920, 1080, 25
FRAMES = 24
CX, CY = W / 2, H / 2

EASE_OUT = {'o': {'x': [0.25], 'y': [0.8]}, 'i': {'x': [0.35], 'y': [1]}}
LINEAR = {'o': {'x': [0.5], 'y': [0.5]}, 'i': {'x': [0.5], 'y': [0.5]}}


def keyed(keys, ease=EASE_OUT):
    """keys: [(frame, value or list)] -> an animated Lottie property."""
    out = []
    for i, (f, v) in enumerate(keys):
        v = v if isinstance(v, list) else [v]
        k = {'t': f, 's': v}
        if i + 1 < len(keys):
            n = len(v)
            k['o'] = {'x': ease['o']['x'] * n, 'y': ease['o']['y'] * n}
            k['i'] = {'x': ease['i']['x'] * n, 'y': ease['i']['y'] * n}
        out.append(k)
    return {'a': 1, 'k': out}


def static(v):
    return {'a': 0, 'k': v}


def transform(opacity=None):
    return {'ty': 'tr', 'p': static([0, 0]), 'a': static([0, 0]), 's': static([100, 100]),
            'r': static(0), 'o': opacity or static(100)}


def layer(name, shapes, ip=0, op=FRAMES):
    return {'ddd': 0, 'ty': 4, 'nm': name, 'sr': 1, 'ip': ip, 'op': op, 'st': 0, 'bm': 0,
            'ks': {'o': static(100), 'r': static(0), 'p': static([CX, CY, 0]),
                   'a': static([0, 0, 0]), 's': static([100, 100, 100])},
            'shapes': shapes}


def rgb(hex_color):
    h = hex_color.lstrip('#')
    return [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)] + [1]


def gradient_disc(name, start, end, d0, d1, stops, fade_from=0.45):
    """A circle filled with a radial gradient, growing from diameter d0 to d1
    between start and end. stops: (offset, '#rrggbb', alpha) from the centre
    out; a band of colour near the edge and clear inside reads as a soft
    shock ring (glaxnimate draws no Lottie blur, gradients are smooth)."""
    colors, alphas = [], []
    for offset, color, alpha in stops:
        colors += [offset] + rgb(color)[:3]
        alphas += [offset, alpha]
    fade = start + (end - start) * fade_from
    return layer(name, [{'ty': 'gr', 'nm': name, 'it': [
        {'ty': 'el', 'p': static([0, 0]), 's': keyed([(start, [d0, d0]), (end, [d1, d1])])},
        {'ty': 'gf', 'o': keyed([(start, 100), (fade, 100), (end, 0)], LINEAR), 'r': 1, 't': 2,
         's': static([0, 0]), 'e': keyed([(start, [d0 / 2, 0]), (end, [d1 / 2, 0])]),
         'h': static(0), 'a': static(0),
         'g': {'p': len(stops), 'k': static(colors + alphas)}},
        transform(),
    ]}], ip=start, op=end + 1)


def flash():
    return gradient_disc('Core flash', 0, 8, 120, 1000,
                         [(0, '#ffffff', 1), (0.18, '#e6f6ff', 0.95), (0.45, '#4db0ff', 0.45),
                          (1, '#2a6bff', 0)], fade_from=0.25)


def sparks(rng, count=30):
    shapes = []
    for i in range(count):
        a = 2 * math.pi * i / count + rng.uniform(-0.09, 0.09)
        r0, r1 = rng.uniform(40, 120), rng.uniform(620, 1050)
        x0, y0 = math.cos(a) * r0, math.sin(a) * r0
        x1, y1 = math.cos(a) * r1, math.sin(a) * r1
        born = rng.choice((0, 0, 1, 2))
        end = born + rng.randint(12, 17)
        length = rng.uniform(7, 14)
        color = rgb(rng.choice(('#ffffff', '#bfe6ff', '#7cc8ff')))
        shapes.append({'ty': 'gr', 'nm': f'spark {i}', 'it': [
            {'ty': 'sh', 'ks': static({'c': False, 'v': [[x0, y0], [x1, y1]],
                                       'i': [[0, 0], [0, 0]], 'o': [[0, 0], [0, 0]]})},
            {'ty': 'tm', 'm': 1, 'o': static(0),
             's': keyed([(born, 0), (end, 100 - length * 0.3)]),
             'e': keyed([(born, length), (end, 100)])},
            {'ty': 'st', 'c': static(color), 'lc': 2, 'lj': 2,
             'o': keyed([(born, 100), (born + (end - born) * 0.5, 85), (end, 0)], LINEAR),
             'w': keyed([(born, rng.uniform(5, 8)), (end, 1.5)])},
            transform(),
        ]})
    return layer('Sparks', shapes, 0, FRAMES)


def energy_ring():
    rng = random.Random('Energy Ring')
    layers = [
        # Lottie draws the first layer on top.
        sparks(rng),
        gradient_disc('Shock ring', 0, 20, 140, 1750,
                      [(0, '#4db0ff', 0), (0.6, '#4db0ff', 0), (0.84, '#7cc8ff', 0.28),
                       (0.95, '#ffffff', 1), (0.975, '#dff6ff', 0.8), (1, '#4db0ff', 0)]),
        gradient_disc('Blue ring', 3, 23, 90, 1250,
                      [(0, '#2a6bff', 0), (0.78, '#2a6bff', 0), (0.92, '#4db0ff', 0.55),
                       (0.97, '#bfe6ff', 0.9), (1, '#4db0ff', 0)]),
        gradient_disc('Violet ring', 5, 23, 60, 900,
                      [(0, '#9a6bff', 0), (0.86, '#9a6bff', 0), (0.96, '#b48cff', 0.6),
                       (1, '#9a6bff', 0)]),
        flash(),
    ]
    return {'v': '5.7.0', 'fr': FPS, 'ip': 0, 'op': FRAMES, 'w': W, 'h': H, 'nm': 'Energy Ring',
            'ddd': 0, 'assets': [], 'layers': layers, 'markers': []}


def preview(json_path, webp_path):
    from PIL import Image
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(['melt', '-silent', '-profile', 'atsc_720p_25', 'glaxnimate:' + str(json_path),
                        f'out={FRAMES - 1}', '-consumer', 'avformat:' + tmp + '/%03d.png',
                        'vcodec=png', 'pix_fmt=rgba', 'mlt_image_format=rgba'],
                       check=True, capture_output=True)
        frames = []
        for name in sorted(os.listdir(tmp))[::2]:
            im = Image.open(os.path.join(tmp, name)).convert('RGBA').resize((256, 144), Image.LANCZOS)
            frames.append(im)
    frames[0].save(webp_path, save_all=True, append_images=frames[1:],
                   duration=int(2000 / FPS), loop=0, lossless=False, quality=75)


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else 'app/elements/overlays')
    path = out / 'Energy Ring.json'
    path.write_text(json.dumps(energy_ring(), separators=(',', ':')))
    if os.environ.get('DISPLAY') or os.environ.get('QT_QPA_PLATFORM'):
        preview(path, out / 'Energy Ring.webp')
    else:
        print('No display: run with xvfb-run -a for the preview.')
    print(f'Energy Ring: {FRAMES} frames, {path.stat().st_size // 1024} KiB')


if __name__ == '__main__':
    main()
