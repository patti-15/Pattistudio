#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate Patti'studio's own overlay elements (sparks, fire, smoke, ...).

Every overlay is a procedural particle animation written as a Lottie JSON file
(played by MLT's glaxnimate producer, like the other Stickers) plus an animated
WebP thumbnail for the Stickers panel. Nothing here comes from a third party:
the shapes, colours and motion are computed below, with a fixed random seed so
the output is reproducible.

    python3 scripts/elements/make_overlays.py app/elements/overlays [name ...]
"""

import json
import math
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw

W, H, FPS = 1920, 1080, 25
KEY_STEP = 2  # a Lottie keyframe every KEY_STEP frames


def lerp(a, b, t):
    return a + (b - a) * t


def mix(c1, c2, t):
    return tuple(lerp(a, b, t) for a, b in zip(c1, c2))


class Particle:
    """A particle is a function frame -> state (or None when not visible)."""

    def __init__(self, kind, fn, start, end):
        self.kind = kind  # 'soft' (radial gradient blob), 'dot', 'rect'
        self.fn = fn
        self.start = start
        self.end = end


# --------------------------------------------------------------------------
# Overlay definitions. Each returns (frames, [Particle]).
# A state is dict(x, y, size, opacity 0..1, color (r,g,b) 0..1, rot deg[, aspect])
# --------------------------------------------------------------------------

def sparks(rng):
    frames = 50
    parts = []
    cx, cy = W / 2, H / 2
    for _ in range(70):
        ang = rng.uniform(0, 2 * math.pi)
        speed = rng.uniform(14, 40)
        life = rng.randint(22, 44)
        size = rng.uniform(16, 34)
        def fn(f, ang=ang, speed=speed, life=life, size=size):
            t = f / life
            if t > 1:
                return None
            drag = (1 - math.exp(-f * 0.08)) / 0.08
            x = cx + math.cos(ang) * speed * drag
            y = cy + math.sin(ang) * speed * drag + 0.6 * f * f
            col = mix((1, 0.95, 0.6), (1, 0.35, 0.05), t)
            return dict(x=x, y=y, size=size * (1 - 0.6 * t), opacity=1 - t ** 2, color=col, rot=0)
        parts.append(Particle('soft', fn, 0, life))
    return frames, parts


def explosion(rng):
    frames = 60
    parts = []
    cx, cy = W / 2, H * 0.55
    # fireball blobs
    for _ in range(26):
        ang = rng.uniform(0, 2 * math.pi)
        dist = rng.uniform(40, 260)
        size0 = rng.uniform(120, 220)
        delay = rng.randint(0, 5)
        def fn(f, ang=ang, dist=dist, size0=size0, delay=delay):
            g = f - delay
            if g < 0 or g > 34:
                return None
            t = g / 34
            e = 1 - (1 - t) ** 3
            x = cx + math.cos(ang) * dist * e
            y = cy + math.sin(ang) * dist * e * 0.7 - 120 * t
            col = mix((1, 0.95, 0.7), (0.85, 0.18, 0.02), min(1, t * 1.4))
            return dict(x=x, y=y, size=size0 * (0.3 + 1.6 * e), opacity=1 - t ** 1.5, color=col, rot=0)
        parts.append(Particle('soft', fn, delay, delay + 34))
    # smoke that follows
    for _ in range(22):
        ang = rng.uniform(0, 2 * math.pi)
        dist = rng.uniform(60, 320)
        size0 = rng.uniform(220, 360)
        delay = rng.randint(8, 16)
        def fn(f, ang=ang, dist=dist, size0=size0, delay=delay):
            g = f - delay
            if g < 0 or f >= frames:
                return None
            t = g / (frames - delay)
            x = cx + math.cos(ang) * dist * (0.5 + t)
            y = cy + math.sin(ang) * dist * 0.5 - 260 * t
            o = 0.55 * math.sin(math.pi * min(1, t * 1.15)) if t < 0.87 else 0
            return dict(x=x, y=y, size=size0 * (0.6 + t), opacity=max(0, o), color=(0.22, 0.2, 0.19), rot=0)
        parts.append(Particle('soft', fn, delay, frames))
    # sparks
    for _ in range(50):
        ang = rng.uniform(0, 2 * math.pi)
        speed = rng.uniform(25, 55)
        life = rng.randint(20, 40)
        def fn(f, ang=ang, speed=speed, life=life):
            if f > life:
                return None
            t = f / life
            drag = (1 - math.exp(-f * 0.1)) / 0.1
            x = cx + math.cos(ang) * speed * drag
            y = cy + math.sin(ang) * speed * drag + 0.7 * f * f
            return dict(x=x, y=y, size=22 * (1 - 0.5 * t), opacity=1 - t, color=(1, 0.8, 0.3), rot=0)
        parts.append(Particle('soft', fn, 0, life))
    return frames, parts


def emitter(rng, frames, count, spawn, make):
    """Particles spawned evenly over a loop so the overlay can repeat."""
    parts = []
    for i in range(count):
        born = (i * frames / count + rng.uniform(0, 3)) % frames
        life, fn0 = make(rng)
        def fn(f, born=born, life=life, fn0=fn0):
            # wrap around the loop so the first frame matches the last
            for g in (f - born, f - born + frames):
                if 0 <= g <= life:
                    return fn0(g / life)
            return None
        parts.append(Particle(spawn, fn, 0, frames))
    return parts


def fire(rng):
    frames = 75
    def make(rng):
        x0 = W / 2 + rng.gauss(0, 170)
        life = rng.uniform(24, 38)
        size0 = rng.uniform(260, 420)
        sway = rng.uniform(-60, 60)
        def fn(t, x0=x0, size0=size0, sway=sway):
            x = x0 + (W / 2 - x0) * 0.5 * t + sway * math.sin(t * 3)
            y = H + 60 - 760 * t
            col = mix((1, 0.92, 0.55), (0.9, 0.2, 0.02), min(1, t * 1.3))
            return dict(x=x, y=y, size=size0 * (1 - 0.75 * t), opacity=(1 - t) ** 1.2, color=col, rot=0)
        return life, fn
    return frames, emitter(rng, frames, 120, 'soft', make)


def smoke(rng):
    frames = 100
    def make(rng):
        x0 = W / 2 + rng.gauss(0, 120)
        life = rng.uniform(60, 90)
        size0 = rng.uniform(200, 320)
        drift = rng.uniform(-200, 200)
        def fn(t, x0=x0, size0=size0, drift=drift):
            x = x0 + drift * t
            y = H + 80 - 900 * t
            grey = lerp(0.75, 0.55, t)
            o = 0.45 * math.sin(math.pi * t)
            return dict(x=x, y=y, size=size0 * (0.6 + 1.4 * t), opacity=o, color=(grey, grey, grey), rot=0)
        return life, fn
    return frames, emitter(rng, frames, 40, 'soft', make)


def snow(rng):
    frames = 125
    def make(rng):
        x0 = rng.uniform(-100, W + 100)
        life = rng.uniform(90, 125)
        size = rng.uniform(10, 28)
        wob = rng.uniform(20, 60)
        def fn(t, x0=x0, size=size, wob=wob):
            return dict(x=x0 + wob * math.sin(t * 7), y=-40 + (H + 80) * t, size=size,
                        opacity=0.9, color=(1, 1, 1), rot=0)
        return life, fn
    return frames, emitter(rng, frames, 160, 'soft', make)


def confetti(rng):
    frames = 100
    palette = [(0.96, 0.26, 0.21), (1, 0.76, 0.03), (0.3, 0.69, 0.31),
               (0.13, 0.59, 0.95), (0.61, 0.15, 0.69), (1, 0.34, 0.6)]
    def make(rng):
        x0 = rng.uniform(0, W)
        life = rng.uniform(60, 95)
        col = rng.choice(palette)
        spin = rng.uniform(-720, 720)
        wob = rng.uniform(30, 90)
        size = rng.uniform(18, 30)
        def fn(t, x0=x0, col=col, spin=spin, wob=wob, size=size):
            return dict(x=x0 + wob * math.sin(t * 9), y=-40 + (H + 80) * t, size=size,
                        opacity=1, color=col, rot=spin * t, aspect=0.5 + 0.5 * abs(math.cos(t * 12)))
        return life, fn
    return frames, emitter(rng, frames, 140, 'rect', make)


def light_leak(rng):
    frames = 125
    parts = []
    colors = [(1, 0.55, 0.15), (1, 0.3, 0.2), (1, 0.8, 0.4), (0.95, 0.4, 0.6)]
    for i in range(7):
        x0, y0 = rng.uniform(-200, W * 0.4), rng.uniform(-200, H + 200)
        x1, y1 = x0 + rng.uniform(300, 900), y0 + rng.uniform(-300, 300)
        size = rng.uniform(700, 1300)
        col = colors[i % len(colors)]
        ph = rng.uniform(0, 2 * math.pi)
        def fn(f, x0=x0, y0=y0, x1=x1, y1=y1, size=size, col=col, ph=ph):
            t = f / frames
            s = 0.5 - 0.5 * math.cos(2 * math.pi * t)  # loops
            o = 0.38 + 0.2 * math.sin(2 * math.pi * t + ph)
            return dict(x=lerp(x0, x1, s), y=lerp(y0, y1, s), size=size, opacity=o, color=col, rot=0)
        parts.append(Particle('soft', fn, 0, frames))
    return frames, parts


def bokeh(rng):
    frames = 125
    parts = []
    for _ in range(36):
        x0, y0 = rng.uniform(0, W), rng.uniform(0, H)
        size = rng.uniform(60, 190)
        col = mix((1, 0.85, 0.55), (0.65, 0.8, 1), rng.random())
        dx, dy = rng.uniform(-80, 80), rng.uniform(-60, 60)
        ph = rng.uniform(0, 2 * math.pi)
        def fn(f, x0=x0, y0=y0, size=size, col=col, dx=dx, dy=dy, ph=ph):
            a = 2 * math.pi * f / frames
            return dict(x=x0 + dx * math.sin(a), y=y0 + dy * math.sin(a + ph), size=size,
                        opacity=0.25 + 0.2 * math.sin(a + ph), color=col, rot=0)
        parts.append(Particle('disc', fn, 0, frames))
    return frames, parts


def rain(rng):
    frames = 50
    def make(rng):
        x0 = rng.uniform(-200, W + 200)
        life = rng.uniform(14, 22)
        length = rng.uniform(50, 90)
        def fn(t, x0=x0, length=length):
            return dict(x=x0 - 120 * t, y=-60 + (H + 120) * t, size=length, opacity=0.55,
                        color=(0.8, 0.85, 0.95), rot=-8, aspect=0.06)
        return life, fn
    return frames, emitter(rng, frames, 220, 'rect', make)


def hearts(rng):
    frames = 100
    palette = [(1, 0.25, 0.4), (1, 0.45, 0.6), (0.95, 0.15, 0.3), (1, 0.6, 0.75)]
    def make(rng):
        x0 = W / 2 + rng.gauss(0, 380)
        life = rng.uniform(60, 90)
        size = rng.uniform(50, 110)
        col = rng.choice(palette)
        wob = rng.uniform(30, 80)
        def fn(t, x0=x0, size=size, col=col, wob=wob):
            o = min(1, t * 5) * (1 - max(0, t - 0.7) / 0.3)
            return dict(x=x0 + wob * math.sin(t * 6), y=H + 60 - (H * 0.9) * t,
                        size=size * (0.6 + 0.4 * min(1, t * 4)), opacity=o, color=col,
                        rot=12 * math.sin(t * 5))
        return life, fn
    return frames, emitter(rng, frames, 40, 'heart', make)


def dust_motes(rng):
    frames = 125
    parts = []
    for _ in range(70):
        x0, y0 = rng.uniform(0, W), rng.uniform(0, H)
        size = rng.uniform(14, 30)
        dx, dy = rng.uniform(-40, 40), rng.uniform(-30, 30)
        ph = rng.uniform(0, 2 * math.pi)
        def fn(f, x0=x0, y0=y0, size=size, dx=dx, dy=dy, ph=ph):
            a = 2 * math.pi * f / frames
            return dict(x=x0 + dx * math.sin(a + ph), y=y0 + dy * math.cos(a + ph), size=size,
                        opacity=0.55 + 0.4 * math.sin(2 * a + ph), color=(1, 0.95, 0.8), rot=0)
        parts.append(Particle('soft', fn, 0, frames))
    return frames, parts


def fireworks(rng):
    frames = 100
    parts = []
    colors = [(1, 0.35, 0.35), (0.4, 0.8, 1), (1, 0.85, 0.3), (0.7, 0.45, 1), (0.4, 1, 0.6)]
    for b in range(5):
        cx, cy = rng.uniform(W * 0.2, W * 0.8), rng.uniform(H * 0.2, H * 0.5)
        start = b * 18 + rng.randint(0, 6)
        col = colors[b % len(colors)]
        for k in range(36):
            ang = 2 * math.pi * k / 36 + rng.uniform(-0.05, 0.05)
            speed = rng.uniform(24, 32)
            life = rng.randint(28, 36)
            def fn(f, ang=ang, speed=speed, life=life, cx=cx, cy=cy, start=start, col=col):
                g = f - start
                if g < 0 or g > life:
                    return None
                t = g / life
                drag = (1 - math.exp(-g * 0.09)) / 0.09
                return dict(x=cx + math.cos(ang) * speed * drag, y=cy + math.sin(ang) * speed * drag + 0.15 * g * g,
                            size=34 * (1 - 0.5 * t), opacity=1 - t ** 2, color=mix((1, 1, 0.9), col, min(1, t * 3)), rot=0)
            parts.append(Particle('soft', fn, start, min(frames, start + life)))
    return frames, parts

def speed_lines(rng):
    """Anime / montage speed lines: thin white streaks flicker around the
    edges and point at the centre (owner request 2026-12-12, gaming edits)."""
    frames = 50
    cx, cy = W / 2, H / 2
    reach = math.hypot(W, H) / 2

    def make(rng):
        ang = rng.uniform(0, 2 * math.pi)
        length = rng.uniform(260, 620)
        r0 = rng.uniform(0.62, 0.95) * reach
        life = rng.uniform(3, 7)

        def fn(t, ang=ang, length=length, r0=r0):
            r = r0 - 80 * t  # a little inward rush
            # Lottie turns clockwise; a rect's long side is vertical (90 deg).
            return dict(x=cx + math.cos(ang) * r, y=cy + math.sin(ang) * r, size=length,
                        opacity=0.85 * (1 - 0.5 * t), color=(1, 1, 1),
                        rot=math.degrees(ang) - 90, aspect=0.012)
        return life, fn
    return frames, emitter(rng, frames, 170, 'rect', make)


def hit_marker(rng):
    """The shooter hit marker: four short white strokes around the centre
    pop out and fade (put it on the frame a shot lands; sound Hit Marker)."""
    frames = 12
    cx, cy = W / 2, H / 2
    parts = []
    for k in range(4):
        ang = math.radians(45 + 90 * k)

        def fn(f, ang=ang):
            t = f / frames
            r = 46 + 34 * (1 - (1 - t) ** 3)
            return dict(x=cx + math.cos(ang) * r, y=cy + math.sin(ang) * r,
                        size=90 - 24 * t, opacity=1.0 if t < 0.55 else (1 - t) / 0.45,
                        color=(1, 1, 1), rot=math.degrees(ang) - 90, aspect=0.11)
        parts.append(Particle('rect', fn, 0, frames))
    return frames, parts


def energy_ring(rng):
    """An energy shockwave ring that bursts out from the centre (ultimates,
    explosions, beat drops)."""
    frames = 20
    cx, cy = W / 2, H / 2
    parts = []
    count = 160
    for i in range(count):
        ang = 2 * math.pi * i / count + rng.uniform(-0.02, 0.02)
        wobble = rng.uniform(0.985, 1.015)

        def fn(f, ang=ang, wobble=wobble):
            t = f / frames
            r = (60 + 900 * (1 - (1 - t) ** 2)) * wobble
            # One colour: a colour change doubles the layers (see lottie()).
            return dict(x=cx + math.cos(ang) * r, y=cy + math.sin(ang) * r,
                        size=52 * (1 - 0.6 * t), opacity=(1 - t) ** 1.5,
                        color=(0.55, 0.82, 1.0), rot=0)
        parts.append(Particle('soft', fn, 0, frames))
    return frames, parts


def _border(u, inset=22):
    """A point on a rectangle running round the frame, u in 0..1 (loops),
    and the direction of travel in degrees."""
    w, h = W - 2 * inset, H - 2 * inset
    d = (u % 1.0) * 2 * (w + h)
    if d < w:
        return inset + d, inset, 0
    d -= w
    if d < h:
        return W - inset, inset + d, 90
    d -= h
    if d < w:
        return W - inset - d, H - inset, 180
    d -= w
    return inset, H - inset - d, 270


def _looped(frames, born, life, fn0):
    """A particle alive from `born` for `life` frames, wrapping round the
    loop so the first frame matches the last."""
    def fn(f):
        for g in (f - born, f - born + frames):
            if 0 <= g <= life:
                return fn0(g / life)
        return None
    return fn


def _tube(color, thickness, opacity, frames, inset=26, flicker=None):
    """Four thin bars, one per side, drawing a continuous line round the
    frame; flicker(f) scales the opacity per frame."""
    parts = []
    w, h = W - 2 * inset, H - 2 * inset
    for x, y, length, rot in ((W / 2, inset, w, 90), (W / 2, H - inset, w, 90),
                              (inset, H / 2, h, 0), (W - inset, H / 2, h, 0)):
        def fn(f, x=x, y=y, length=length, rot=rot):
            k = flicker(f) if flicker else 1.0
            return dict(x=x, y=y, size=length + thickness, opacity=opacity * k, color=color,
                        rot=rot, aspect=thickness / (length + thickness))
        parts.append(Particle('rect', fn, 0, frames))
    return parts


def _halo(color, count, size, opacity, frames, inset=26, flicker=None):
    """Overlapping soft blobs along the border: a continuous soft glow."""
    parts = []
    for i in range(count):
        x, y, _ = _border(i / count, inset)
        def fn(f, x=x, y=y, i=i):
            k = flicker(f, i) if flicker else 1.0
            return dict(x=x, y=y, size=size, opacity=opacity * k, color=color, rot=0)
        parts.append(Particle('soft', fn, 0, frames))
    return parts


def neon_border(rng):
    """A neon tube round the edge of the picture with two bright comets
    chasing along it (gaming frame)."""
    frames = 75
    color = (0.25, 1.0, 0.12)
    parts = _halo(color, 150, 64, 0.16, frames)
    parts += _tube(color, 7, 0.75, frames)
    parts += _tube((0.85, 1.0, 0.8), 2.5, 0.9, frames)
    for comet in range(2):
        for k in range(34):
            def fn(f, comet=comet, k=k):
                u = f / frames + comet / 2 - k * 0.0035
                x, y, _ = _border(u, 26)
                fade = 1 - k / 34
                return dict(x=x, y=y, size=22 + 72 * fade, opacity=0.15 + 0.85 * fade ** 1.8,
                            color=(0.9, 1.0, 0.85) if k < 4 else color, rot=0)
            parts.append(Particle('soft', fn, 0, frames))
    return frames, parts


def electric_border(rng):
    """Lightning crackling round the edge of the picture: jagged bolts
    flash along a flickering blue tube."""
    frames = 50
    inset = 26
    blue, core = (0.3, 0.68, 1.0), (0.88, 0.96, 1.0)
    perimeter = 2 * (W + H - 4 * inset)

    def flick(f, i=0):
        return 0.75 + 0.25 * math.sin(f * 2.1 + i * 0.7) * math.sin(f * 0.9 + i * 0.3)

    parts = _halo(blue, 110, 80, 0.13, frames, inset, flick)
    parts += _tube(blue, 4, 0.55, frames, inset, flick)
    for i in range(75):
        born = (i * frames / 75 + rng.uniform(0, 2)) % frames
        life = rng.choice((2, 3, 3, 4))
        u0 = rng.uniform(0, 1)
        span = rng.uniform(240, 520) / perimeter
        n = 8
        pts = []
        for j in range(n + 1):
            x, y, ang = _border(u0 + span * j / n, inset)
            nx, ny = -math.sin(math.radians(ang)), math.cos(math.radians(ang))
            off = 0 if j in (0, n) else rng.uniform(-22, 22)
            pts.append((x + nx * off, y + ny * off))
        cx, cy = pts[n // 2]
        parts.append(Particle('soft', _looped(frames, born, life, lambda t, cx=cx, cy=cy: dict(
            x=cx, y=cy, size=300, opacity=0.42 * (1 - t), color=blue, rot=0)), 0, frames))
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            length = math.hypot(x1 - x0, y1 - y0) + 3
            rot = math.degrees(math.atan2(y1 - y0, x1 - x0)) - 90
            mx, my = (x0 + x1) / 2, (y0 + y1) / 2
            for col, thick, op in ((blue, 13, 0.45), (core, 3.5, 1.0)):
                def fn(t, mx=mx, my=my, length=length, rot=rot, col=col, thick=thick, op=op):
                    k = 1.0 if t < 0.5 else 0.55 + 0.45 * math.cos(t * 9)
                    return dict(x=mx, y=my, size=length, opacity=op * k, color=col, rot=rot,
                                aspect=thick / length)
                parts.append(Particle('rect', _looped(frames, born, life, fn), 0, frames))
    return frames, parts


OVERLAYS = {
    'Sparks Burst': sparks,
    'Explosion': explosion,
    'Fire': fire,
    'Smoke': smoke,
    'Snow': snow,
    'Confetti': confetti,
    'Light Leak': light_leak,
    'Bokeh Lights': bokeh,
    'Rain': rain,
    'Floating Hearts': hearts,
    'Dust Motes': dust_motes,
    'Fireworks': fireworks,
    'Speed Lines': speed_lines,
    'Hit Marker': hit_marker,
    # Energy Ring: scripts/elements/make_energy_ring.py (Lottie shapes).
    'Neon Border': neon_border,
    'Electric Border': electric_border,
}


# --------------------------------------------------------------------------
# Lottie output
# --------------------------------------------------------------------------

def anim(values):
    """values: list of (frame, list). Linear keyframes, or a static value."""
    if all(v == values[0][1] for _, v in values):
        # A static one-dimensional value (opacity, rotation) must be a plain
        # number; glaxnimate reads [x] as invalid and draws nothing.
        v = values[0][1]
        return {'a': 0, 'k': v[0] if len(v) == 1 else v}
    keys = []
    for (f, v), nxt in zip(values, values[1:] + [None]):
        k = {'t': f, 's': v}
        if nxt is not None:
            n = len(v)
            k['i'] = {'x': [1] * n, 'y': [1] * n}
            k['o'] = {'x': [0] * n, 'y': [0] * n}
        keys.append(k)
    return {'a': 1, 'k': keys}


def r3(v):
    return round(v, 3)


def shape_for(kind, color):
    r, g, b = (r3(c) for c in color)
    if kind == 'heart':
        # A heart from two cubic halves, 100 units wide, centred on (0, 0).
        v = [[0, 40], [-50, -10], [-25, -40], [0, -20], [25, -40], [50, -10]]
        i = [[25, -25], [0, 25], [-15, 0], [0, -12], [-15, 0], [0, -20]]
        o = [[-25, -25], [0, -20], [15, 0], [0, -12], [15, 0], [0, 25]]
        geo = {'ty': 'sh', 'ks': {'a': 0, 'k': {'c': True, 'v': v, 'i': i, 'o': o}}, 'nm': 'Heart'}
        fill = {'ty': 'fl', 'c': {'a': 0, 'k': [r, g, b, 1]}, 'o': {'a': 0, 'k': 100}, 'r': 1, 'nm': 'Fill'}
    elif kind == 'rect':
        geo = {'ty': 'rc', 'd': 1, 's': {'a': 0, 'k': [100, 100]}, 'p': {'a': 0, 'k': [0, 0]},
               'r': {'a': 0, 'k': 0}, 'nm': 'Rect'}
        fill = {'ty': 'fl', 'c': {'a': 0, 'k': [r, g, b, 1]}, 'o': {'a': 0, 'k': 100}, 'r': 1, 'nm': 'Fill'}
    else:
        geo = {'ty': 'el', 'd': 1, 's': {'a': 0, 'k': [100, 100]}, 'p': {'a': 0, 'k': [0, 0]}, 'nm': 'Ellipse'}
        if kind == 'disc':
            stops = [0, r, g, b, 0.85, r, g, b, 1, r, g, b, 0, 0.9, 0.85, 0.75, 1, 0]
        else:  # soft radial blob
            stops = [0, r, g, b, 0.5, r, g, b, 1, r, g, b, 0, 1, 0.45, 0.45, 1, 0]
        fill = {'ty': 'gf', 't': 2, 'o': {'a': 0, 'k': 100}, 's': {'a': 0, 'k': [0, 0]},
                'e': {'a': 0, 'k': [50, 0]}, 'h': {'a': 0, 'k': 0}, 'a': {'a': 0, 'k': 0},
                'g': {'p': 3, 'k': {'a': 0, 'k': stops}}, 'r': 1, 'nm': 'Gradient'}
    tr = {'ty': 'tr', 'p': {'a': 0, 'k': [0, 0]}, 'a': {'a': 0, 'k': [0, 0]}, 's': {'a': 0, 'k': [100, 100]},
          'r': {'a': 0, 'k': 0}, 'o': {'a': 0, 'k': 100}, 'nm': 'Transform'}
    return [{'ty': 'gr', 'it': [geo, fill, tr], 'nm': 'Particle'}]


def lottie(name, frames, parts):
    layers = []
    for idx, p in enumerate(parts):
        samples = []
        first = None
        for f in range(frames + 1):
            st = p.fn(min(f, frames))
            if st is not None and first is None:
                first = f
            if st is not None:
                samples.append((f, st))
        if not samples:
            continue
        # keyframes every KEY_STEP frames, plus the first and last visible frames
        keep = {samples[0][0], samples[-1][0]} | {f for f, _ in samples if f % KEY_STEP == 0}
        ks = [(f, s) for f, s in samples if f in keep]
        # single-colour shape: take the colour from the middle sample, animate the rest
        mid = ks[len(ks) // 2][1]
        pos = anim([(f, [r3(s['x']), r3(s['y'])]) for f, s in ks])
        scale = anim([(f, [r3(s['size'] * s.get('aspect', 1)), r3(s['size'])]) for f, s in ks])
        opac = anim([(f, [r3(100 * max(0.0, min(1.0, s['opacity'])))]) for f, s in ks])
        rot = anim([(f, [r3(s['rot'])]) for f, s in ks])
        # an animated colour would need one shape per state; blend the colour via
        # a few stacked layers instead: early colour fading into late colour.
        start_col, end_col = ks[0][1]['color'], ks[-1][1]['color']
        ip, op = ks[0][0], ks[-1][0] + 1
        def layer(col, opac_anim, suffix):
            return {'ddd': 0, 'ind': len(layers) + 1, 'ty': 4, 'nm': f'p{idx}{suffix}', 'sr': 1,
                    'ks': {'o': opac_anim, 'r': rot, 'p': pos, 'a': {'a': 0, 'k': [0, 0, 0]}, 's': scale},
                    'ao': 0, 'shapes': shape_for(p.kind, col), 'ip': ip, 'op': op, 'st': 0, 'bm': 0}
        if start_col == end_col:
            layers.append(layer(mid['color'], opac, ''))
        else:
            n = max(1, len(ks) - 1)
            fade_out = anim([(f, [r3(100 * max(0.0, min(1.0, s['opacity'])) * (1 - i / n))])
                             for i, (f, s) in enumerate(ks)])
            fade_in = anim([(f, [r3(100 * max(0.0, min(1.0, s['opacity'])) * (i / n))])
                            for i, (f, s) in enumerate(ks)])
            layers.append(layer(end_col, fade_in, 'b'))
            layers.append(layer(start_col, fade_out, 'a'))
    # Lottie draws the first layer on top; keep emission order bottom-up
    layers.reverse()
    for i, l in enumerate(layers):
        l['ind'] = i + 1
    return {'v': '5.7.0', 'fr': FPS, 'ip': 0, 'op': frames, 'w': W, 'h': H, 'nm': name,
            'ddd': 0, 'assets': [], 'layers': layers, 'markers': []}


# --------------------------------------------------------------------------
# Thumbnail (animated WebP, 384x216, drawn from the same particle states)
# --------------------------------------------------------------------------

TW, TH = 384, 216


def sprite(kind, size_px, color, opacity, aspect=1.0):
    d = max(2, int(size_px))
    im = Image.new('RGBA', (d, d), (0, 0, 0, 0))
    px = im.load()
    rgb = tuple(int(255 * c) for c in color)
    for y in range(d):
        for x in range(d):
            r = math.hypot((x + 0.5) / d * 2 - 1, (y + 0.5) / d * 2 - 1)
            if r >= 1:
                continue
            if kind == 'disc':
                a = 0.9 if r < 0.85 else 0.9 - (r - 0.85) / 0.15 * 0.9
            else:
                a = 1 - r / 0.5 * 0.55 if r < 0.5 else 0.45 * (1 - (r - 0.5) / 0.5)
            px[x, y] = rgb + (int(255 * a * opacity),)
    if aspect != 1.0:
        im = im.resize((max(1, int(d * aspect)), d))
    return im


def thumbnail(frames, parts, path):
    sx = TW / W
    imgs = []
    for f in range(0, frames, 3):
        bg = Image.new('RGBA', (TW, TH), (0, 0, 0, 0))
        for p in parts:
            st = p.fn(f)
            if st is None or st['opacity'] <= 0.01:
                continue
            d = st['size'] * sx
            if p.kind == 'heart':
                d2 = max(4, int(d))
                im = Image.new('RGBA', (d2, d2), (0, 0, 0, 0))
                dr = ImageDraw.Draw(im)
                pts = []
                for k in range(40):
                    a = 2 * math.pi * k / 40
                    hx = 16 * math.sin(a) ** 3
                    hy = 13 * math.cos(a) - 5 * math.cos(2 * a) - 2 * math.cos(3 * a) - math.cos(4 * a)
                    pts.append((d2 / 2 + hx * d2 / 36, d2 / 2 - hy * d2 / 36))
                dr.polygon(pts, fill=tuple(int(255 * c) for c in st['color']) + (int(255 * min(1, st['opacity'])),))
                im = im.rotate(st['rot'], expand=True)
            elif p.kind == 'rect':
                w, h = max(1, d * st.get('aspect', 1)), max(1, d)
                im = Image.new('RGBA', (int(w) + 1, int(h) + 1), tuple(int(255 * c) for c in st['color']) + (255,))
                # PIL turns counter-clockwise, Lottie clockwise.
                im = im.rotate(-st['rot'], expand=True)
            else:
                im = sprite(p.kind, d, st['color'], min(1, st['opacity']))
            x, y = int(st['x'] * sx - im.width / 2), int(st['y'] * sx - im.height / 2)
            layer = Image.new('RGBA', (TW, TH), (0, 0, 0, 0))
            layer.paste(im, (x, y))
            bg = Image.alpha_composite(bg, layer)
        imgs.append(bg)
    imgs[0].save(path, save_all=True, append_images=imgs[1:], duration=int(3000 / FPS), loop=0,
                 lossless=False, quality=70)


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else 'app/elements/overlays')
    only = set(sys.argv[2:])  # optional overlay names: write only these
    out.mkdir(parents=True, exist_ok=True)
    for name, make in OVERLAYS.items():
        if only and name not in only:
            continue
        frames, parts = make(random.Random(name))
        data = lottie(name, frames, parts)
        (out / f'{name}.json').write_text(json.dumps(data, separators=(',', ':')))
        thumbnail(frames, parts, out / f'{name}.webp')
        print(f'{name}: {frames} frames, {len(data["layers"])} layers, '
              f'{(out / f"{name}.json").stat().st_size // 1024} KiB')


if __name__ == '__main__':
    main()
