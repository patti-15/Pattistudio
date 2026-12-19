#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Patti'studio logo animations (filter sets) into app/filter-sets.

Put your logo (a PNG with transparency) on a track above the video and add
one of these to it; each starts at the playhead:

  - Logo Slide Through: flies in with motion blur, shines, flies out (a logo
    transition over a cut).
  - Logo Slam: lands from far away with a flash and a shake.
  - Logo Glitch: jumps in through RGB-split glitches, holds, glitches out.
  - Logo Neon Flicker: lights up like a neon sign (flicker, then glow).
  - Logo Spin Reveal: turns in from the side with a flash and settles.
  - Logo Corner Watermark: fades in small in the bottom-right corner and
    stays, with a passing shine now and then.

Only stock MLT / frei0r / FFmpeg filters, so nothing extra is installed.

    python3 scripts/elements/make_logo_motion.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from make_gaming import write  # noqa: E402
from make_looks import FPS, dict_affine, jitter, t  # noqa: E402

LOGO = 0.6  # the logo fills 60 % of the frame while it holds


def box(zoom, dx=0.0, dy=0.0, opacity=1.0):
    """qtblend rectangle: the clip scaled by `zoom` round the centre,
    moved by dx / dy percent of the frame."""
    w = 100 * zoom
    return '%.2f%% %.2f%% %.2f%% %.2f%% %g' % (-(w - 100) / 2 + dx, -(w - 100) / 2 + dy, w, w, opacity)


def keys(points):
    """(frame, type, value) -> MLT animation string; type '' = linear,
    '~' = smooth, '|' = hold."""
    return ';'.join('%s%s=%s' % (t(f), k, v) for f, k, v in points)


def motion(points):
    return dict_affine({'transition.rect': keys(points)})


def blur(points):
    """Horizontal motion blur: sigma per frame (vertical stays sharp)."""
    k = keys(points)
    return ('avfilter.gblur', {'av.sigma': k, 'av.sigmaV': 0.01, 'shotcut:filter': 'blur_gaussian_av'})


def brightness(points, alpha=False):
    # alpha -1: the logo's alpha fades with the level too (a sign that goes
    # dark is see-through, not a black box).
    props = {'alpha': -1} if alpha else {}
    props['level'] = keys(points)
    return ('brightness', props)


def slide_through():
    n, hold = int(0.35 * FPS), int(1.4 * FPS)
    end = n + hold + n
    write('Logo Slide Through', [
        motion([(0, '', box(LOGO, -130)), (n, '~', box(LOGO)), (n + hold, '', box(LOGO)),
                (end, '', box(LOGO, 130))]),
        blur([(0, '', 40), (n - 2, '', 18), (n + 2, '', 0), (n + hold, '', 0), (end, '', 40)]),
        brightness([(0, '', 1), (n + 6, '', 1), (n + 10, '', 1.8), (n + 16, '', 1), (end, '', 1)]),
    ], 'logo slide through transition fly in out motion blur shine brand intro outro stinger',
        anchor=True, lead=0, sound='sounds/Woosh.flac')


def punch_in():
    hit = int(0.25 * FPS)
    end = int(2.4 * FPS)
    shake = [(hit + f, '', box(LOGO * (1.12 - 0.12 * f / 10), 1.2 * (1 - f / 10) * jitter(f, 5),
                                0.8 * (1 - f / 10) * jitter(f, 6)))
             for f in range(0, 11, 2)]
    write('Logo Slam', [
        motion([(0, '', box(LOGO * 3.2, opacity=0)), (hit - 1, '', box(LOGO * 1.3, opacity=1))] + shake
               + [(end - 6, '', box(LOGO)), (end, '', box(LOGO * 0.9, opacity=0))]),
        brightness([(0, '', 1), (hit - 1, '', 1), (hit, '', 2.4), (hit + 6, '', 1)]),
    ], 'logo punch in slam impact land shake flash brand intro stinger',
        anchor=True, lead=hit / FPS, sound='sounds/Impact Hit.flac')


def glitch():
    n, hold = int(0.4 * FPS), int(1.6 * FPS)
    end = n + hold + n
    frames = list(range(0, n)) + list(range(n + hold, end + 1))
    pos = [(0, '', box(LOGO, opacity=0))]
    split = [(0, '', '0.5')]
    for i, f in enumerate(frames):
        on = (i % 3) != 1  # flicker: two frames visible, one hidden
        if f < n:
            visible = on and f > 2
        else:
            visible = on and f < end - 2
        pos.append((f, '|', box(LOGO * (1 + 0.06 * jitter(i, 3)), 6 * jitter(i, 4), 2 * jitter(i, 7),
                                1 if visible else 0)))
        split.append((f, '|', '%.3f' % (0.5 + 0.25 * jitter(i, 8))))
        if f == n - 1:
            pos.append((n, '|', box(LOGO)))
            split.append((n, '|', '0.5'))
    write('Logo Glitch', [
        motion(pos),
        ('frei0r.rgbsplit0r', {'0': 0.5, '1': keys(split)}),
    ], 'logo glitch digital rgb split flicker jump cyber brand intro outro stinger',
        anchor=True, lead=0, sound='sounds/Rewind.flac')


def neon_flicker():
    end = int(2.6 * FPS)
    flick = [(0, '|', 0.0), (3, '|', 1.4), (5, '|', 0.1), (8, '|', 1.2), (9, '|', 0.2), (13, '|', 1.6),
             (15, '', 1.3), (22, '~', 1.0), (end - 8, '', 1.0), (end - 6, '|', 0.2), (end - 4, '|', 1.2),
             (end - 2, '', 0.0), (end, '', 0.0)]
    # The neon lights up with the big flick at frame 13 and its glow
    # tightens from 0.7 to 0.4, then fades out with the sign.
    glow = [(0, '|', 0.7), (13, '', 0.7), (22, '~', 0.4), (end, '', 0.4)]
    strength = [(0, '|', 0.0), (13, '', 1.0), (end - 8, '', 1.0), (end, '', 0.0)]
    write('Logo Neon Flicker', [
        motion([(0, '', box(LOGO)), (end, '', box(LOGO * 1.04))]),
        brightness(flick, alpha=True),
        ('pattistudio_glow', {'0': keys(glow), 'strength': keys(strength)}),
    ], 'logo neon flicker sign glow light up electric brand intro stinger',
        anchor=True, lead=0)


def spin_reveal():
    n = int(0.45 * FPS)
    end = int(2.4 * FPS)
    rot = keys([(0, '', -200), (n, '~', 8), (n + 6, '~', 0), (end, '', 0)])
    rect = keys([(0, '', box(LOGO * 0.2, -40, opacity=0)), (n, '~', box(LOGO * 1.06)),
                 (n + 6, '~', box(LOGO)), (end - 6, '', box(LOGO)), (end, '', box(LOGO * 1.2, opacity=0))])
    write('Logo Spin Reveal', [
        dict_affine({'transition.rect': rect, 'transition.fix_rotate_x': rot}),
        brightness([(0, '', 1), (n - 1, '', 1), (n, '', 2.0), (n + 6, '', 1)]),
    ], 'logo spin reveal rotate turn in flash brand intro stinger',
        anchor=True, lead=n / FPS, sound='sounds/Woosh.flac')


def corner_watermark():
    n = int(0.6 * FPS)
    small = 0.16
    # bottom-right corner with a small margin
    dx = 50 - small * 50 - 3
    dy = 50 - small * 50 - 4
    shine = [(0, '', 1)]
    period = 6 * FPS
    for k in range(1, 100):  # a shine every 6 s for 10 minutes
        f = k * period
        shine += [(f - 4, '', 1), (f, '', 1.7), (f + 6, '', 1)]
    write('Logo Corner Watermark', [
        motion([(0, '', box(small, dx, dy, 0)), (n, '~', box(small, dx, dy, 0.9))]),
        brightness(shine),
    ], 'logo corner watermark brand channel bug small bottom right shine',
        anchor=True, lead=0)


def main():
    slide_through()
    punch_in()
    glitch()
    neon_flicker()
    spin_reveal()
    corner_watermark()


if __name__ == '__main__':
    main()
