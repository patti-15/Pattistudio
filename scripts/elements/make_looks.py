#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Patti'studio "look" presets (filter sets) into app/filter-sets.

Short-form style looks, built only from stock MLT / frei0r filters:
Cinematic Film, VHS Retro, Dreamy Glow, Y2K Pop, Neon Night, Glitch Burst,
B&W Film and Strobe. Animated parts are keyframed for 60 seconds, so they
work on any normal clip.

    python3 scripts/elements/make_looks.py
"""
import math
import os
from xml.sax.saxutils import escape

OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'app', 'filter-sets')
SECONDS = 60
FPS = 30


def t(frame):
    s = frame / FPS
    return '%02d:%02d:%06.3f' % (s // 3600, (s % 3600) // 60, s % 60)


def jitter(i, seed):
    v = math.sin(i * 12.9898 + seed * 78.233) * 43758.5453
    return 2 * (v - math.floor(v)) - 1


def rect(zoom, dx=0.0, dy=0.0):
    w = 100 * zoom
    return '%.2f%% %.2f%% %.2f%% %.2f%% 1' % (-(w - 100) / 2 + dx, -(w - 100) / 2 + dy, w, w)


AFFINE = {'transition.fill': 1, 'transition.distort': 0, 'transition.valign': 'middle',
          'transition.halign': 'center', 'transition.threads': 0,
          'background': 'color:#00000000'}


def write(name, filters, keywords):
    xml = ['<?xml version="1.0" encoding="utf-8"?>',
           '<mlt LC_NUMERIC="C" version="7.42.0" root="" parent="producer0" in="00:00:00.000" out="00:09:59.960">',
           '  <producer id="producer0" in="00:00:00.000" out="00:09:59.960">',
           '    <property name="length">00:10:00.000</property>',
           '    <property name="eof">pause</property>',
           '    <property name="resource">black</property>',
           '    <property name="aspect_ratio">1</property>',
           '    <property name="mlt_service">color</property>',
           '    <property name="shotcut:filtersClipboard">1</property>',
           '    <property name="pattistudio:keywords">%s</property>' % escape(keywords)]
    for i, (service, props) in enumerate(filters):
        xml.append('    <filter id="filter%d" out="00:09:59.960">' % i)
        xml.append('      <property name="mlt_service">%s</property>' % service)
        for k, v in props.items():
            xml.append('      <property name="%s">%s</property>' % (escape(k), escape(str(v))))
        xml.append('    </filter>')
    xml += ['  </producer>', '</mlt>', '']
    path = os.path.join(OUT, "Patti'studio " + name)
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(xml))
    print('wrote', path)


def bars(top):
    """Static black bars, `top` of the frame height each, as two filled
    boxes sized from the frame height (they fit every preview size). Drawn
    in YUV: Cinematic Bars (qtcrop) takes every frame through RGBA and back,
    which halved the speed of the looks with bars (bench_effects.py at
    1080p, one core: Letterbox 42 -> 82 fps, Cinematic Film 18 -> 25 fps).
    The animated Cinematic Bars effect keeps qtcrop."""
    return [('avfilter.drawbox', {'av.x': 0, 'av.y': 0, 'av.w': 'iw', 'av.h': 'ih*%g' % top,
                                  'av.color': 'black', 'av.t': 'fill'}),
            ('avfilter.drawbox', {'av.x': 0, 'av.y': 'ih*%g' % (1 - top), 'av.w': 'iw',
                                  'av.h': 'ih*%g+1' % top, 'av.color': 'black', 'av.t': 'fill'})]


def dict_affine(props):
    """A zoom / shake movement. Without rotation it is a qtblend filter,
    which passes untouched frames through for free (affine redraws every
    frame, about 6x slower at 1080p: tests/engine/bench_effects.py)."""
    if 'transition.fix_rotate_x' not in props:
        return ('qtblend', {'shotcut:filter': 'pattistudioMotionKeys',
                            'rect': props['transition.rect']})
    p = dict(AFFINE)
    p['shotcut:filter'] = 'affineSizePosition'
    p.update(props)
    return ('affine', p)


# frei0r IIR blur amount -> avfilter.gblur sigma (px at 1080p) that looks the
# same (30-46 dB, fitted with melt on a test chart). gblur is ~10x faster
# while active and IIR blur breaks into streaks from about 0.85.
IIR_TO_SIGMA = ((0, 0), (0.05, 0.8), (0.1, 1.2), (0.2, 2), (0.3, 3), (0.35, 4), (0.4, 5.5),
                (0.45, 7), (0.5, 9), (0.55, 11.5), (0.6, 15), (0.65, 19), (0.7, 25),
                (0.75, 32), (0.8, 40), (0.85, 50))


def iir_sigma(amount):
    for (a0, s0), (a1, s1) in zip(IIR_TO_SIGMA, IIR_TO_SIGMA[1:]):
        if amount <= a1:
            return s0 + (s1 - s0) * max(0.0, amount - a0) / (a1 - a0)
    return IIR_TO_SIGMA[-1][1]


def motion_blur_keys(amount, start, frames, outgoing):
    """Frame-based Gaussian ramp for Blur In/Out. See PresetUi.blurKeys."""
    values = []
    for i in range(frames + 1):
        t = (i if outgoing else frames - i) / frames
        values.append(f"{start+i}={iir_sigma(amount * t * t):.2f}")
    keys = ";".join(values)
    return {"av.sigma": keys, "av.sigmaV": keys}


def blur_out(amount, frames):
    """A Gaussian blur from IIR-blur strength `amount` easing out (quadratic,
    as an "e" key) to sharp over `frames`, one key per frame."""
    keys = []
    for f in range(frames + 1):
        p = f / frames
        a = amount * (1 - p) ** 2
        keys.append('%s=%.2f' % (t(f), iir_sigma(a)))
    # sigmaV too: the Blur: Gaussian panel keeps both in step.
    return ('avfilter.gblur', {'shotcut:filter': 'blur_gaussian_av', 'av.sigma': ';'.join(keys),
                               'av.sigmaV': ';'.join(keys)})


def grade(lift, gamma, gain):
    p = {}
    for prefix, rgb in (('lift', lift), ('gamma', gamma), ('gain', gain)):
        for c, v in zip('rgb', rgb):
            p['%s_%s' % (prefix, c)] = v
    p['shotcut:filter_version'] = 1
    return ('lift_gamma_gain', p)


def bursts(every, length, make_on, make_off, seed=1, discrete=True):
    """Keyframes: short bursts at irregular times, off in between."""
    keys = []
    f = int(0.3 * FPS)
    i = 0
    total = SECONDS * FPS
    sep = '|=' if discrete else '='
    keys.append('%s%s%s' % (t(0), sep, make_off()))
    while f < total:
        for k in range(0, int(length * FPS), 2):
            keys.append('%s%s%s' % (t(f + k), sep, make_on(i * 7 + k)))
        keys.append('%s%s%s' % (t(f + int(length * FPS)), sep, make_off()))
        i += 1
        f += int(every * FPS * (0.7 + 0.6 * abs(jitter(i, seed))))
    return ';'.join(keys)


def main():
    # Cinematic: teal shadows, warm highlights, soft contrast, fine grain,
    # vignette and 2.39:1 bars.
    write('Cinematic Film', [
        grade((0.0, 0.02, 0.05), (1.0, 1.0, 1.02), (1.08, 1.02, 0.94)),
        ('frei0r.saturat0r', {'0': 0.115}),
        ('grain', {'noise': 12, 'contrast': 100, 'brightness': 100}),
        ('vignette', {'radius': 0.6, 'smooth': 1.0, 'opacity': 0.35, 'mode': 1}),
    ] + bars(0.122), 'cinematic film movie look teal orange grade grain bars trend')

    # VHS: chroma shift, scanlines, noise, washed colors, a wobble, and the
    # PLAY label with the tape time.
    wobble = ';'.join('%s|=%s' % (t(f), rect(1.03, 0.4 * jitter(f, 3), 0.6 * jitter(f, 4) if f % 40 < 4 else 0))
                      for f in range(0, SECONDS * FPS, 2))
    # The movement comes first: qtblend draws with the alpha of its input,
    # and frei0r filters may leave alpha below opaque (Windows CI 2026-12-12).
    write('VHS Retro', [
        dict_affine({'transition.rect': wobble}),
        ('frei0r.rgbsplit0r', {'0': 0.5, '1': 0.52}),
        grade((0.04, 0.03, 0.06), (1.05, 1.0, 1.0), (0.95, 0.95, 1.0)),
        ('frei0r.saturat0r', {'0': 0.1}),
        ('grain', {'noise': 30, 'contrast': 100, 'brightness': 100}),
        ('frei0r.scanline0r', {'shotcut:filter': 'scanlines'}),
        ('dynamictext', {'argument': 'PLAY ▶\n#timecode#', 'geometry': '5% 6% 50% 20% 1',
                         'family': 'Courier New', 'size': 64, 'weight': 700, 'fgcolour': '#ffffffff',
                         'olcolour': '#aa000000', 'outline': 2, 'bgcolour': '#00000000',
                         'halign': 'left', 'valign': 'top', 'pad': 0,
                         'shotcut:filter': 'dynamicText'}),
    ], 'vhs retro 90s tape camcorder old video trend')

    # Dreamy: soft glow, lifted pastel shadows, a touch brighter.
    write('Dreamy Glow', [
        ('pattistudio_glow', {'0': 0.45}),
        grade((0.06, 0.04, 0.07), (1.05, 1.02, 1.04), (1.04, 1.0, 1.02)),
        ('frei0r.saturat0r', {'0': 0.14}),
        ('vignette', {'radius': 0.7, 'smooth': 1.2, 'opacity': 0.15, 'mode': 1}),
    ], 'dreamy glow soft focus pastel aesthetic bloom trend')

    # Y2K Pop (2026 trend research: Y2K aesthetic filters): bright, glossy
    # and saturated, cyan shadows and pink highlights and a light colour
    # fringe. No frei0r.glow: even at 0.05 it washes a game frame out
    # (mean luma 113 -> 159).
    write('Y2K Pop', [
        ('avfilter.eq', {'av.contrast': 1.08, 'av.saturation': 1.4, 'av.brightness': 0.02}),
        grade((0.0, 0.0, 0.02), (1.0, 1.0, 1.02), (1.05, 0.99, 1.05)),
        ('frei0r.rgbsplit0r', {'0': 0.506, '1': 0.5}),
        ('vignette', {'radius': 0.75, 'smooth': 1.2, 'opacity': 0.12, 'mode': 1}),
    ], 'y2k 2000s aesthetic pop glossy bloom pink cyan chrome bright trend')

    # Neon night: magenta shadows, cyan highlights, glow, strong contrast.
    write('Neon Night', [
        grade((0.06, -0.02, 0.08), (0.95, 1.0, 1.05), (0.95, 1.08, 1.15)),
        ('frei0r.saturat0r', {'0': 0.16}),
        ('pattistudio_glow', {'0': 0.3}),
        ('vignette', {'radius': 0.55, 'smooth': 1.0, 'opacity': 0.4, 'mode': 1}),
    ], 'neon cyberpunk synthwave night purple cyan glow trend')

    # Glitch bursts: every 1-2 s a 0.25 s burst of RGB split and jumps.
    write('Glitch Burst', [
        dict_affine({'transition.rect': bursts(1.5, 0.27,
                                               lambda i: rect(1.06, 2.8 * jitter(i, 6), 1.5 * jitter(i, 7)),
                                               lambda: rect(1.0))}),
        ('frei0r.rgbsplit0r', {'0': 0.5,
                               '1': bursts(1.5, 0.27, lambda i: '%.3f' % (0.5 + 0.22 * jitter(i, 5)),
                                           lambda: '0.5')}),
        ('brightness', {'level': bursts(1.5, 0.27, lambda i: '%.2f' % (1.0 + 0.35 * abs(jitter(i, 8))),
                                        lambda: '1')}),
    ], 'glitch burst rgb split digital distortion error trend')

    # B&W film: grayscale, grain, flicker, scratches and vignette.
    write('Black & White Film', [
        ('frei0r.saturat0r', {'0': 0.0}),
        grade((0.02, 0.02, 0.02), (1.0, 1.0, 1.0), (1.05, 1.05, 1.05)),
        ('grain', {'noise': 35, 'contrast': 100, 'brightness': 100}),
        ('oldfilm', {'delta': 8, 'every': 30, 'brightnessdelta_up': 12, 'brightnessdelta_down': 18,
                     'brightnessdelta_every': 60, 'unevendevelop_up': 30, 'unevendevelop_down': 10,
                     'unevendevelop_duration': 70}),
        ('vignette', {'radius': 0.55, 'smooth': 1.0, 'opacity': 0.5, 'mode': 1}),
    ], 'black white film old movie noir grayscale grain flicker')

    # Strobe: white flashes on a steady rhythm (2 per second).
    strobe = ';'.join('%s=%s;%s=1' % (t(f), '2.6', t(f + 4)) for f in range(0, SECONDS * FPS, FPS // 2))
    write('Strobe', [
        ('brightness', {'level': strobe}),
    ], 'strobe flash flicker party club beat light')

    # Intros (CapCut-style openers): the clip arrives with a fast eased zoom,
    # spin or flash, with motion blur that clears as it settles.
    n = int(0.45 * FPS)
    write('Zoom Blur In', [
        dict_affine({'transition.rect': '%sq=%s;%s=%s' % (t(0), rect(1.45), t(n), rect(1.0))}),
        blur_out(0.55, n),
    ], 'zoom blur in intro opener fast whoosh transition start trend')
    # Spin: a key per frame, the zoom always large enough that the turned
    # picture still covers the frame (no black corners).
    spin_n = n + 3
    rects, angles = [], []
    for f in range(spin_n + 1):
        p = 1 - 2 ** (-10 * f / spin_n)
        a = math.radians(120 * (1 - p))
        cover = abs(math.cos(a)) + 16 / 9 * abs(math.sin(a)) if a < math.pi / 2 else 16 / 9
        cover = max(cover, abs(math.cos(a)) * 9 / 16 + abs(math.sin(a)) * 1.0 + 0.0, cover)
        zoom = max(1.0, cover * (1 + 0.04 * (1 - p))) * (1 + 0.15 * (1 - p))
        if f == spin_n:
            zoom, a = 1.0, 0.0  # ends exactly on the untouched picture
        rects.append('%s=%s' % (t(f), rect(zoom)))
        angles.append('%s=%.2f' % (t(f), -math.degrees(a)))
    write('Spin Blur In', [
        dict_affine({'transition.rect': ';'.join(rects), 'transition.fix_rotate_x': ';'.join(angles)}),
        blur_out(0.5, spin_n),
    ], 'spin blur in intro opener rotate whoosh transition start trend')
    write('Flash Zoom In', [
        dict_affine({'transition.rect': '%sh=%s;%s=%s' % (t(0), rect(1.25), t(n), rect(1.0))}),
        ('brightness', {'level': '%se=3.2;%s=1' % (t(0), t(int(0.3 * FPS)))}),
    ], 'flash zoom in intro opener white punch start trend')
    write('Shake Blur Hit', [
        dict_affine({'transition.rect': ';'.join(
            '%s=%s' % (t(f), rect(1.08, 3.5 * (1 - f / 18) * jitter(f, 1), 2.5 * (1 - f / 18) * jitter(f, 2)))
            for f in range(0, 18, 2)) + ';%sh=%s;%s=%s' % (t(18), rect(1.08), t(28), rect(1.0))}),
        # (settles back to the untouched picture: it stayed 8 % zoomed in)
        blur_out(0.35, 14),
        ('frei0r.rgbsplit0r', {'0': '%se=0.56;%s=0.5' % (t(0), t(12)), '1': 0.5}),
    ], 'shake blur hit impact rgb split start trend punch')


if __name__ == '__main__':
    main()
    # Mark the frames each filter changes (see mark_active_ranges.py).
    import sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import mark_active_ranges
    mark_active_ranges.main()
