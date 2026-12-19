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

    def __init__(self, kind, fn, start, end, path=None, width=0.0):
        self.kind = kind  # 'soft' (radial gradient blob), 'dot', 'rect', 'bolt'
        self.fn = fn
        self.start = start
        self.end = end
        # a 'bolt' is one stroked polyline (canvas points) `width` wide; its
        # state only animates the opacity
        self.path = path
        self.width = width


# --------------------------------------------------------------------------
# Overlay definitions. Each returns (frames, [Particle]).
# A state is dict(x, y, size, opacity 0..1, color (r,g,b) 0..1, rot deg[, aspect])
# --------------------------------------------------------------------------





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




def smoke(rng):
    """Rising smoke that loops: many soft puffs of different greys that
    swell, curl sideways and thin out, over a low haze at the base."""
    frames = 100

    def make(rng):
        x0 = W / 2 + rng.gauss(0, 230)
        life = rng.uniform(70, 100)
        size0 = rng.uniform(260, 460)
        drift = rng.uniform(-260, 260)
        curl = rng.uniform(40, 110) * rng.choice((-1, 1))
        ph = rng.uniform(0, 6.3)
        shade = rng.uniform(0.42, 0.78)

        def fn(t, x0=x0, size0=size0, drift=drift, curl=curl, ph=ph, shade=shade):
            x = x0 + drift * t * t + curl * math.sin(t * 4 + ph)
            y = H + 120 - 1050 * t
            # one grey per puff: a colour change would need a second layer
            # per puff, which doubles what the preview has to draw
            grey = shade * 0.92
            o = 0.4 * math.sin(math.pi * min(1, t * 1.05)) ** 1.2
            return dict(x=x, y=y, size=size0 * (0.55 + 2.0 * t), opacity=o,
                        color=(grey, grey, grey * 1.02), rot=0)
        return life, fn

    def haze(f):
        k = 0.9 + 0.1 * math.sin(2 * math.pi * f / frames * 2)
        return dict(x=W / 2, y=H + 60, size=900, opacity=0.4 * k, color=(0.55, 0.55, 0.56),
                    rot=0, aspect=2.2)
    return frames, [Particle('soft', haze, 0, frames)] + emitter(rng, frames, 54, 'soft', make)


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
        # Depth: most pieces mid-size, some close to the camera (big, a
        # little see-through) and some far away (small, slower).
        depth = rng.random()
        size = 16 + 46 * depth ** 1.6
        speed = 1.0 + 0.4 * depth
        shade = 0.8 + 0.2 * rng.random()
        col = tuple(c * shade for c in col)
        def fn(t, x0=x0, col=col, spin=spin, wob=wob, size=size, speed=speed, depth=depth):
            return dict(x=x0 + wob * math.sin(t * 9), y=-60 + (H + 120) * min(1.0, t * speed), size=size,
                        opacity=0.85 if depth > 0.85 else 1, color=col, rot=spin * t,
                        aspect=0.15 + 0.55 * abs(math.cos(t * 12)))
        return life, fn
    return frames, emitter(rng, frames, 170, 'rect', make)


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


def _halo(color, size, opacity, frames, inset=26, flicker=None):
    """A soft glow along the border: stacked strokes round the frame, widest
    first, adding up to `opacity` on the line and fading out in small steps.
    (It was over a hundred overlapping soft blobs, most of what a border
    cost to play.)"""
    path = [(inset, inset), (W - inset, inset), (W - inset, H - inset), (inset, H - inset), (inset, inset)]
    steps = 7
    layer = 1 - (1 - opacity) ** (1 / steps)  # the layers add up to `opacity`
    parts = []
    for width in (size * (1 - 0.85 * i / (steps - 1)) for i in range(steps)):
        def fn(f):
            k = flicker(f) if flicker else 1.0
            return {'x': 0, 'y': 0, 'size': 100, 'opacity': layer * k, 'color': color, 'rot': 0}
        parts.append(Particle('bolt', fn, 0, frames, path=path, width=width))
    return parts


def neon_border(rng):
    """A neon tube round the edge of the picture with two bright comets
    chasing along it (gaming frame)."""
    frames = 75
    color = (0.25, 1.0, 0.12)
    parts = _halo(color, 64, 0.22, frames)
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

    parts = _halo(blue, 80, 0.16, frames, inset, flick)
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
        # One stroked path per colour (it was one bar per segment and
        # colour: 16 layers a bolt, 1389 in all, the slowest overlay to play)
        for col, thick, op in ((blue, 13, 0.45), (core, 3.5, 1.0)):
            def fn(t, col=col, op=op):
                k = 1.0 if t < 0.5 else 0.55 + 0.45 * math.cos(t * 9)
                return {'x': 0, 'y': 0, 'size': 100, 'opacity': op * k, 'color': col, 'rot': 0}
            parts.append(Particle('bolt', _looped(frames, born, life, fn), 0, frames,
                                  path=pts, width=thick))
    return frames, parts



def _heading(vx, vy):
    return math.degrees(math.atan2(vy, vx))


def _ballistic(cx, cy, ang, speed, drag, gravity, g):
    """Position and velocity g frames after launch with drag and gravity."""
    d = (1 - math.exp(-g * drag)) / drag
    v = math.exp(-g * drag)
    x = cx + math.cos(ang) * speed * d
    y = cy + math.sin(ang) * speed * d + gravity * g * g
    vx = math.cos(ang) * speed * v
    vy = math.sin(ang) * speed * v + 2 * gravity * g
    return x, y, vx, vy


def _streak(x, y, vx, vy, width, stretch, opacity, color, min_len=1.0):
    """A motion-blurred spark: an ellipse stretched along its velocity."""
    speed = math.hypot(vx, vy)
    return dict(x=x, y=y, size=width, opacity=opacity, color=color,
                rot=_heading(vx, vy), aspect=max(min_len, speed * stretch / max(1.0, width)))








def dust_motes(rng):
    """Floating dust in a light beam: soft glowing specks of different
    sizes and depths drift and twinkle (loops)."""
    frames = 125
    parts = []
    for _ in range(90):
        x0, y0 = rng.uniform(0, W), rng.uniform(0, H)
        depth = rng.random()
        size = 8 + 26 * depth ** 2
        dx, dy = rng.uniform(-40, 40) * (0.5 + depth), rng.uniform(-30, 30) * (0.5 + depth)
        ph = rng.uniform(0, 2 * math.pi)
        kind = 'soft' if depth > 0.75 else 'hot'

        def fn(f, x0=x0, y0=y0, size=size, dx=dx, dy=dy, ph=ph, depth=depth):
            a = 2 * math.pi * f / frames
            o = (0.35 + 0.5 * (1 - depth)) * (0.6 + 0.4 * math.sin(2 * a + ph))
            return dict(x=x0 + dx * math.sin(a + ph), y=y0 + dy * math.cos(a + ph), size=size,
                        opacity=o, color=(1, 0.93, 0.78), rot=0)
        parts.append(Particle(kind, fn, 0, frames))
    return frames, parts




def hit_marker(rng):
    """The shooter hit marker: four bold white ticks with a dark edge round
    the centre snap out, settle and fade (put it on the frame a shot lands;
    sound Hit Marker)."""
    frames = 14
    cx, cy = W / 2, H / 2
    parts = []
    for shadow in (True, False):
        for k in range(4):
            ang = math.radians(45 + 90 * k)

            def fn(f, ang=ang, shadow=shadow):
                t = f / frames
                pop = 1 - (1 - min(1, f / 3)) ** 2
                r = 52 + 40 * pop + 12 * t
                length = 96 * (1.25 - 0.25 * pop)
                o = 1.0 if t < 0.55 else (1 - t) / 0.45
                width = 24 if shadow else 14
                return dict(x=cx + math.cos(ang) * r, y=cy + math.sin(ang) * r,
                            size=length + (10 if shadow else 0), opacity=o * (0.55 if shadow else 1),
                            color=(0.05, 0.05, 0.07) if shadow else (1, 1, 1),
                            rot=math.degrees(ang) - 90, aspect=width / (length + (10 if shadow else 0)))
            parts.append(Particle('rect', fn, 0, frames))
    return frames, parts


def target_lock(rng):
    """Seeker brief, Target Lock: thin crimson corner brackets close in round
    a target from wide, snap shut with a bright flash, hold with a slow
    pulse and fade (move and size it onto the target; sound Target Lock)."""
    frames = 30
    cx, cy = W / 2, H / 2
    crimson, flash = (0.847, 0.094, 0.22), (1.0, 0.55, 0.6)
    arm, half = 58.0, 150.0
    parts = []
    for shadow in (True, False):
        for sx in (-1, 1):
            for sy in (-1, 1):
                for horizontal in (False, True):
                    def fn(f, sx=sx, sy=sy, horizontal=horizontal, shadow=shadow):
                        # Closes in over 6 frames (ease out), a flash on the
                        # lock, then a slow breath; fades over the last 4.
                        u = min(1.0, f / 6)
                        close = 1 - (1 - u) ** 3
                        b = half * (1.8 - 0.8 * close) * (1 + 0.025 * math.sin(max(0, f - 8) * 0.5))
                        o = min(1.0, f / 2 + 0.25) * (1.0 if f < frames - 4 else (frames - f) / 4)
                        lit = max(0.0, 1 - abs(f - 6.5) / 2.5)
                        color = tuple(c + (h - c) * lit for c, h in zip(crimson, flash))
                        width = (18 if shadow else 9) * (1 + 0.4 * lit)
                        length = arm + (8 if shadow else 0)
                        if horizontal:
                            x, y, rot = cx + sx * (b - arm / 2), cy + sy * b, 90
                        else:
                            x, y, rot = cx + sx * b, cy + sy * (b - arm / 2), 0
                        return dict(x=x, y=y, size=length, aspect=width / length, rot=rot,
                                    opacity=o * (0.6 if shadow else 1),
                                    color=(0.02, 0.02, 0.03) if shadow else color)
                    parts.append(Particle('rect', fn, 0, frames))
    return frames, parts


OVERLAYS = {
    # Fire, Explosion, Sparks Burst, Fireworks: make_fire.py, make_explosion.py,
    # make_bursts.py (Lottie shapes).
    'Smoke': smoke,
    'Snow': snow,
    'Confetti': confetti,
    'Light Leak': light_leak,
    'Bokeh Lights': bokeh,
    'Rain': rain,
    'Floating Hearts': hearts,
    'Dust Motes': dust_motes,
    'Speed Lines': speed_lines,
    'Hit Marker': hit_marker,
    'Target Lock': target_lock,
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


def shape_for(kind, color, part=None):
    r, g, b = (r3(c) for c in color)
    if kind == 'bolt':
        n = len(part.path)
        geo = {'ty': 'sh', 'ks': {'a': 0, 'k': {'c': False, 'v': [[r3(x), r3(y)] for x, y in part.path],
                                                'i': [[0, 0]] * n, 'o': [[0, 0]] * n}}, 'nm': 'Bolt'}
        fill = {'ty': 'st', 'c': {'a': 0, 'k': [r, g, b, 1]}, 'o': {'a': 0, 'k': 100},
                'w': {'a': 0, 'k': part.width}, 'lc': 2, 'lj': 2, 'nm': 'Stroke'}
    elif kind == 'heart':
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
        elif kind in ('hot', 'streak'):
            # A glowing particle: a near-white core fading into the colour
            # and out to clear (fire, sparks, flashes). A streak is the same
            # shape stretched along its motion (aspect > 1, rot = heading).
            wr, wg, wb = (r3(c + (1 - c) * 0.75) for c in (r, g, b))
            stops = [0, wr, wg, wb, 0.3, r, g, b, 1, r, g, b, 0, 1, 0.3, 0.8, 1, 0]
        elif kind == 'billow':
            # A fireball billow: bright inside, a darker rim with a defined
            # edge, so overlapping billows show their shapes (not one blur).
            lr, lg, lb = (r3(c + (1 - c) * 0.45) for c in (r, g, b))
            dr, dg, db = (r3(c * 0.45) for c in (r, g, b))
            stops = [0, lr, lg, lb, 0.55, r, g, b, 0.86, dr, dg, db, 1, dr, dg, db,
                     0, 1, 0.55, 0.95, 0.86, 0.85, 1, 0]
        else:  # soft radial blob
            stops = [0, r, g, b, 0.5, r, g, b, 1, r, g, b, 0, 1, 0.45, 0.45, 1, 0]
        fill = {'ty': 'gf', 't': 2, 'o': {'a': 0, 'k': 100}, 's': {'a': 0, 'k': [0, 0]},
                'e': {'a': 0, 'k': [50, 0]}, 'h': {'a': 0, 'k': 0}, 'a': {'a': 0, 'k': 0},
                'g': {'p': 4 if kind == 'billow' else 3, 'k': {'a': 0, 'k': stops}}, 'r': 1,
                'nm': 'Gradient'}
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
                    'ao': 0, 'shapes': shape_for(p.kind, col, p), 'ip': ip, 'op': op, 'st': 0,
                    'bm': 0}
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
            if p.kind == 'bolt':
                layer = Image.new('RGBA', (TW, TH), (0, 0, 0, 0))
                ImageDraw.Draw(layer).line([(x * sx, y * sx) for x, y in p.path], width=max(1, round(p.width * sx)),
                                           fill=tuple(int(255 * c) for c in st['color'])
                                           + (int(255 * min(1, st['opacity'])),), joint='curve')
                bg = Image.alpha_composite(bg, layer)
                continue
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
