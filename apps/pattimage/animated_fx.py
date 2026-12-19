"""Animated overlays made on this computer: electric and fire frames that run
around a picture's outline, and logo animations (stingers) for cuts.

Every function returns RGBA PIL frames; `write_frames` saves them as PNGs that
`video_cutout.pack` turns into a transparent .mov for Patti'studio. Frames of
the frame effects loop: the last frame leads smoothly into the first.
"""

from __future__ import annotations

import functools
import math
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

FRAME_COLORS = {
    "Electric Blue": (0.25, 0.75, 1.0),
    "Empatti Green": (0.22, 1.0, 0.08),
    "Death Knight Purple": (0.77, 0.15, 1.0),
    "Legendary Gold": (1.0, 0.82, 0.1),
    "Blood Red": (1.0, 0.12, 0.2),
}

FIRE_PALETTES = {
    "Fire": [(0.0, (0, 0, 0)), (0.18, (110, 8, 0)), (0.4, (220, 50, 4)),
             (0.62, (255, 130, 16)), (0.82, (255, 215, 90)), (1.0, (255, 250, 220))],
    "Blue Fire": [(0.0, (0, 0, 0)), (0.18, (0, 18, 110)), (0.4, (10, 80, 230)),
                  (0.62, (40, 170, 255)), (0.82, (150, 230, 255)), (1.0, (240, 252, 255))],
    "Green Fire": [(0.0, (0, 0, 0)), (0.18, (0, 70, 10)), (0.4, (20, 170, 20)),
                   (0.62, (60, 255, 40)), (0.82, (190, 255, 140)), (1.0, (245, 255, 235))],
    "Purple Fire": [(0.0, (0, 0, 0)), (0.18, (60, 0, 90)), (0.4, (150, 20, 220)),
                    (0.62, (210, 80, 255)), (0.82, (240, 180, 255)), (1.0, (255, 245, 255))],
}

STINGER_STYLES = ("Slide Through", "Punch In", "Glitch", "Neon Reveal", "Fire Burst",
                  "Corner Watermark")


# ---------------------------------------------------------------- helpers


def _rgba(image):
    return np.asarray(image.convert("RGBA"), dtype=np.float32) / 255.0


def _to_image(rgb, alpha):
    """Premultiplied float rgb + alpha -> straight RGBA image."""
    alpha = np.clip(alpha, 0.0, 1.0)
    safe = np.where(alpha > 1e-4, alpha, 1.0)[..., None]
    straight = np.clip(rgb / safe, 0.0, 1.0)
    out = np.dstack([straight, alpha])
    return Image.fromarray((out * 255.0 + 0.5).astype(np.uint8), "RGBA")


def _blur(a, sigma):
    """Gaussian blur; wide blurs run on a smaller copy (same look, much faster)."""
    if sigma <= 6:
        return cv2.GaussianBlur(a, (0, 0), sigma, borderType=cv2.BORDER_CONSTANT)
    h, w = a.shape[:2]
    f = min(sigma / 3.0, 8.0)
    small = cv2.resize(a, (max(1, round(w / f)), max(1, round(h / f))), interpolation=cv2.INTER_AREA)
    small = cv2.GaussianBlur(small, (0, 0), sigma / f, borderType=cv2.BORDER_CONSTANT)
    return cv2.resize(small, (w, h), interpolation=cv2.INTER_LINEAR)


def _glow(light, size):
    """Layered glow: tight, medium and wide halos that read as light."""
    s = max(size, 1.0)
    return (light + _blur(light, 0.08 * s) * 1.1 + _blur(light, 0.22 * s) * 0.8
            + _blur(light, 0.6 * s) * 0.5)


def _tonemap(rgb):
    return 1.0 - np.exp(-rgb * 1.6)


def _over(effect_rgb, effect_alpha, base_rgb, base_alpha):
    """Premultiplied effect over premultiplied base."""
    return (effect_rgb + base_rgb * (1.0 - effect_alpha[..., None]),
            effect_alpha + base_alpha * (1.0 - effect_alpha))


def _padded(image, left, top, right, bottom):
    px = _rgba(image)
    h, w = px.shape[:2]
    out = np.zeros((h + top + bottom, w + left + right, 4), np.float32)
    out[top:top + h, left:left + w] = px
    return out


def _loop_waves(rng, count, cycles, freqs):
    """Random waves periodic in both position (0..1 around the outline) and time."""
    return [(rng.uniform(0.4, 1.0) / (k + 1), int(rng.integers(freqs[0], freqs[1] + 1)) * (k + 1),
             int(rng.integers(1, cycles + 1)) * rng.choice((-1, 1)), rng.uniform(0, 2 * np.pi))
            for k in range(count)]


def _wave(waves, u, t):
    out = np.zeros_like(u)
    for amp, freq, cyc, phase in waves:
        out += amp * np.sin(2 * np.pi * (freq * u + cyc * t) + phase)
    return out / max(sum(w[0] for w in waves), 1e-6)


def outline(alpha, count=720):
    """The subject's outline as `count` evenly spaced points with outward normals."""
    mask = (alpha > 0.5).astype(np.uint8)
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    if not contours:
        raise ValueError("The picture has nothing to put a frame around")
    contour = max(contours, key=cv2.contourArea)[:, 0, :].astype(np.float32)
    contour = cv2.approxPolyDP(contour, 1.5, True)[:, 0, :] if len(contour) > 50 else contour
    closed = np.vstack([contour, contour[:1]])
    seg = np.linalg.norm(np.diff(closed, axis=0), axis=1)
    dist = np.concatenate([[0], np.cumsum(seg)])
    samples = np.linspace(0, dist[-1], count, endpoint=False)
    pts = np.stack([np.interp(samples, dist, closed[:, 0]),
                    np.interp(samples, dist, closed[:, 1])], axis=1)
    tangent = np.roll(pts, -2, axis=0) - np.roll(pts, 2, axis=0)
    tangent /= np.maximum(np.linalg.norm(tangent, axis=1, keepdims=True), 1e-6)
    normal = np.stack([tangent[:, 1], -tangent[:, 0]], axis=1)
    # Point outwards: a small step along the normal must leave the mask.
    h, w = mask.shape
    probe = np.clip((pts + normal * 3).round().astype(int), 0, [w - 1, h - 1])
    if mask[probe[:, 1], probe[:, 0]].mean() > 0.5:
        normal = -normal
    return pts, normal


def outlines(alpha, count=720, merge=0, keep=0.03, limit=16):
    """Every sizeable outline (all the letters of a title, not just one),
    each as (points, normals); `count` points are shared by length. `merge`
    closes gaps narrower than that many pixels first."""
    mask = (alpha > 0.5).astype(np.uint8)
    if merge > 1:
        kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (int(merge) | 1, int(merge) | 1))
        mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, kernel)
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    if not contours:
        raise ValueError("The picture has nothing to put a frame around")
    contours = sorted(contours, key=cv2.contourArea, reverse=True)[:limit]
    biggest = cv2.contourArea(contours[0])
    contours = [c for c in contours if cv2.contourArea(c) >= biggest * keep]
    lengths = [cv2.arcLength(c, True) for c in contours]
    total = sum(lengths)
    out = []
    for c, length in zip(contours, lengths, strict=True):
        single = np.zeros_like(mask)
        cv2.drawContours(single, [c], -1, 1, -1)
        out.append(outline(single.astype(np.float32), max(24, round(count * length / total))))
    return out


def _subject(image, pad):
    """Padded picture; a fully opaque picture gets a frame around its rectangle."""
    px = _padded(image, pad, pad, pad, pad)
    alpha = px[..., 3]
    return px, alpha


# ---------------------------------------------------------------- electric


def electric_frames(image, frames=48, color="Electric Blue", strength=1.0, bolts=3, seed=7,
                    pad=None, start=0, picture=True, scale=None):
    """Crackling lightning that runs around the picture's outline (a loop).
    `scale` sets the lightning's size in pixels-of-subject (default: the
    picture's size)."""
    rgb_color = np.array(FRAME_COLORS.get(color, color), np.float32)
    size = scale or max(image.size)
    pad = int(np.clip(size * 0.12, 24, 160)) if pad is None else pad
    px, alpha = _subject(image, pad)
    h, w = alpha.shape
    rings = outlines(alpha, 720, merge=max(3, max(image.size) * 0.02))
    pts = np.vstack([r[0] for r in rings])
    normal = np.vstack([r[1] for r in rings])
    n = len(pts)
    rng = np.random.default_rng(seed)
    amp = max(3.0, size * 0.012) * strength
    strands = [{"slow": _loop_waves(rng, 3, 2, (3, 6)), "fast": _loop_waves(rng, 4, 6, (18, 40)),
                    "offset": rng.uniform(-0.3, 0.8), "flicker": _loop_waves(rng, 2, 8, (0, 0))}
               for _ in range(bolts)]
    base_rgb = px[..., :3] * px[..., 3:4]
    width = max(1, round(size / 350 * strength))
    for f in range(start, start + frames):
        t = f / max(frames, 1)
        core = np.zeros((h, w), np.float32)
        rng_f = np.random.default_rng(seed * 7919 + f)
        for s in strands:
            level = float(np.clip(0.75 + 0.35 * _wave(s["flicker"], np.zeros(1), t)[0], 0.35, 1.0))
            for ring_pts, ring_normal in rings:
                m = len(ring_pts)
                u = np.arange(m) / m
                # Smooth sway + fast crackle + a fresh jagged edge every frame.
                jag = np.repeat(rng_f.normal(0, 0.35, m // 6 + 1), 6)[:m]
                disp = amp * (s["offset"] + 0.9 * _wave(s["slow"], u, t)
                              + 0.7 * _wave(s["fast"], u, t) + jag)
                line = ring_pts + ring_normal * disp[:, None]
                cv2.polylines(core, [np.round(line * 16).astype(np.int32)], True, level, width,
                              cv2.LINE_AA, shift=4)
        # Short forks jump out from the outline and vanish within a few frames.
        fork_rng = np.random.default_rng(seed * 1000 + f // 2)
        for _ in range(int(3 + 3 * strength)):
            i = int(fork_rng.integers(n))
            p = pts[i].copy()
            direction = normal[i] + fork_rng.normal(0, 0.45, 2)
            direction /= max(np.linalg.norm(direction), 1e-6)
            path = [p.copy()]
            step = amp * 2.2
            for k in range(int(fork_rng.integers(3, 7))):
                jitter = np.array([-direction[1], direction[0]]) * fork_rng.normal(0, step * 0.6)
                p = p + direction * step * (1 - k * 0.1) + jitter
                path.append(p.copy())
            cv2.polylines(core, [np.round(np.array(path) * 16).astype(np.int32)], False,
                          float(fork_rng.uniform(0.5, 1.0)), max(1, width - 1), cv2.LINE_AA, shift=4)
        halo = _glow(core, size * 0.1 * strength)
        light = halo[..., None] * rgb_color * 2.6 + _blur(core, 0.8)[..., None] * 1.6
        light = _tonemap(light)
        effect_alpha = np.clip(light.max(axis=2), 0, 1)
        if not picture:
            yield _to_image(light, effect_alpha)
            continue
        rgb, a = _over(light, effect_alpha, base_rgb, px[..., 3])
        yield _to_image(rgb, a)


# ---------------------------------------------------------------- neon


def neon_frames(image, frames=48, color="Empatti Green", strength=1.0, comets=2, seed=3):
    """A neon line around the outline with bright comets chasing round it (a loop)."""
    rgb_color = np.array(FRAME_COLORS.get(color, color), np.float32)
    size = max(image.size)
    pad = int(np.clip(size * 0.1, 20, 140))
    px, alpha = _subject(image, pad)
    h, w = alpha.shape
    pts, normal = outline(cv2.dilate(alpha, np.ones((5, 5), np.uint8)), 900)
    pts = pts + normal * max(2.0, size * 0.012)
    n = len(pts)
    width = max(2, round(size / 260 * strength))
    base_rgb = px[..., :3] * px[..., 3:4]
    segs = np.round(np.stack([pts, np.roll(pts, -1, axis=0)], axis=1) * 16).astype(np.int32)
    base = np.zeros((h, w), np.float32)
    cv2.polylines(base, [np.round(pts * 16).astype(np.int32)], True, 1.0, width, cv2.LINE_AA, shift=4)
    tail = max(8, n // 5)
    for f in range(frames):
        t = f / frames
        pulse = 0.22 + 0.05 * math.sin(2 * np.pi * 2 * t)
        line = base * pulse
        core = np.zeros_like(line)
        heads = [int((t + c / comets) * n) % n for c in range(comets)]
        for head in heads:
            for k in range(tail):
                i = (head - k) % n
                level = (1 - k / tail) ** 1.6
                cv2.line(line, tuple(segs[i, 0]), tuple(segs[i, 1]), 0.3 + 2.2 * level,
                         width + round(3 * level), cv2.LINE_AA, shift=4)
                if k < tail // 3:
                    cv2.line(core, tuple(segs[i, 0]), tuple(segs[i, 1]), level, width,
                             cv2.LINE_AA, shift=4)
        halo = _glow(line, size * 0.07 * strength)
        light = _tonemap(halo[..., None] * rgb_color * 1.6 + _blur(line, 0.7)[..., None] * rgb_color * 0.8
                         + core[..., None] * 1.5)
        effect_alpha = np.clip(light.max(axis=2), 0, 1)
        rgb, a = _over(light, effect_alpha, base_rgb, px[..., 3])
        yield _to_image(rgb, a)


# ---------------------------------------------------------------- fire


def _periodic_noise(rng, h, w, scale):
    """Smooth noise that wraps around in both directions (an endless loop)."""
    field = rng.standard_normal((h, w)).astype(np.float32)
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.rfftfreq(w)[None, :]
    falloff = np.exp(-((fx * w / scale[0]) ** 2 + (fy * h / scale[1]) ** 2))
    out = np.fft.irfft2(np.fft.rfft2(field) * falloff, s=(h, w)).astype(np.float32)
    out -= out.min()
    return out / max(out.max(), 1e-6)


def _palette_lut(stops):
    xs = np.linspace(0, 1, 256)
    pos = [s[0] for s in stops]
    cols = np.array([s[1] for s in stops], np.float32) / 255.0
    return np.stack([np.interp(xs, pos, cols[:, c]) for c in range(3)], axis=1).astype(np.float32)


def palette_from_color(color):
    """A fire palette in one colour: dark, the colour, then white-hot."""
    from PIL import ImageColor

    r, g, b = ImageColor.getrgb(color)[:3]
    return [(0.0, (0, 0, 0)), (0.2, (r // 3, g // 3, b // 3)), (0.45, (r, g, b)),
            (0.7, ((r + 255) // 2, (g + 255) // 2, (b + 255) // 2)), (1.0, (255, 255, 245))]


def fire_frames(image, frames=48, palette="Fire", height=1.0, seed=11, margins=None,
                picture=True, start=0, count=None):
    """Flames that rise from the picture's outline, with embers (a loop)."""
    stops = palette if isinstance(palette, list) else FIRE_PALETTES.get(palette, FIRE_PALETTES["Fire"])
    lut = _palette_lut(stops)
    size = max(image.size)
    side = int(np.clip(size * 0.1, 20, 140))
    top = int(np.clip(size * 0.32 * height, 40, 420))
    if margins is None:
        px = _padded(image, side, top, side, side // 2)
    else:
        # Drawing inside a picture that already has room around the subject.
        px = _rgba(image)
        side = max(4, margins)
        top = max(8, round(margins * 2.2 * height))
    alpha = px[..., 3]
    h, w = alpha.shape
    mask = (alpha > 0.5).astype(np.float32)
    outside = cv2.distanceTransform((mask < 0.5).astype(np.uint8), cv2.DIST_L2, 5)
    reach = side * 0.32
    iso = np.exp(-outside / reach) * (mask < 0.5)
    # Heat carried upwards from the outline: flames lean up.
    up = np.zeros_like(mask)
    rim = np.clip(iso * 1.2, 0, 1)
    steps = 24
    for k in range(steps):
        shift = int(top * k / steps)
        moved = np.zeros_like(rim)
        moved[: h - shift] = rim[shift:]
        up = np.maximum(up, moved * (1 - k / steps) ** 1.4)
    heat = np.clip(np.maximum(iso, _blur(up, side * 0.12)) * (1 - mask * 0.85), 0, 1)
    rng = np.random.default_rng(seed)
    big = _periodic_noise(rng, h, w, (w / max(size / 14, 1), h / max(size / 5, 1)))
    small = _periodic_noise(rng, h, w, (w / max(size / 34, 1), h / max(size / 12, 1)))
    sway = _loop_waves(rng, 3, 1, (1, 3))
    rows = np.arange(h)[:, None].astype(np.float32)
    cols = np.arange(w)[None, :].astype(np.float32)
    # Embers: start on the top half of the outline and rise, each on its own loop.
    pts, _ = outline(alpha, 360)
    topmost = pts[pts[:, 1] < np.percentile(pts[:, 1], 60)]
    embers = [(topmost[int(rng.integers(len(topmost)))], rng.uniform(0, 1), int(rng.integers(1, 3)),
               rng.uniform(-0.25, 0.25), rng.uniform(0.8, 2.2)) for _ in range(int(14 + size / 60))]
    base_rgb = px[..., :3] * px[..., 3:4]
    for f in range(start, start + (count or frames)):
        f %= frames
        t = f / frames
        dx = (_wave(sway, rows[:, 0] / h, t) * side * 0.15)[:, None]
        map_x = (cols + dx) % w
        map_y1 = (rows + t * h) % h            # one full turn per loop
        map_y2 = (rows + 2 * t * h) % h        # small detail rises faster
        n1 = cv2.remap(big, np.broadcast_to(map_x, (h, w)).astype(np.float32),
                       np.broadcast_to(map_y1, (h, w)).astype(np.float32), cv2.INTER_LINEAR,
                       borderMode=cv2.BORDER_WRAP)
        n2 = cv2.remap(small, np.broadcast_to(map_x, (h, w)).astype(np.float32),
                       np.broadcast_to(map_y2, (h, w)).astype(np.float32), cv2.INTER_LINEAR,
                       borderMode=cv2.BORDER_WRAP)
        noise = np.clip((0.6 * n1 + 0.4 * n2 - 0.5) * 2.2 + 0.5, 0, 1)
        # Tongues: the noise eats the heat away; only hot spots stay yellow.
        level = np.clip((heat - (1 - noise) * 0.8) / 0.55, 0, 1) ** 1.3
        color = lut[np.clip((level * 255).astype(np.int32), 0, 255)]
        flame_a = np.clip((level - 0.06) / 0.3, 0, 1)
        flame = color * flame_a[..., None]
        sparks = np.zeros((h, w), np.float32)
        for origin, phase, speed, drift, radius in embers:
            life = (t * speed + phase) % 1.0
            y = origin[1] - life * top * 1.3
            x = origin[0] + drift * top * life + math.sin((life + phase) * 6 * np.pi) * side * 0.08
            if 0 <= y < h and 0 <= x < w:
                cv2.circle(sparks, (int(x * 4), int(y * 4)), int(radius * 4), float(1 - life),
                           -1, cv2.LINE_AA, shift=2)
        sparks = _glow(sparks, size * 0.02)
        spark_rgb = sparks[..., None] * lut[200][None, None, :]
        light = flame + _blur(flame, side * 0.25) * 0.5 + spark_rgb
        light = np.clip(light, 0, 1)
        effect_alpha = np.clip(np.maximum(flame_a, light.max(axis=2)), 0, 1)
        if not picture:
            # On its own the fire is light: dark smoke would show as a shadow.
            yield _to_image(light, np.clip(light.max(axis=2) * 1.25, 0, 1))
            continue
        rgb, a = _over(light, effect_alpha, base_rgb, px[..., 3])
        yield _to_image(rgb, a)


# ---------------------------------------------------------------- logo


def prepare_logo(image):
    """A logo with a dark background becomes a logo with transparency; glows
    keep their soft edges. A logo that is already transparent is kept."""
    px = _rgba(image)
    if px[..., 3].min() >= 0.9:
        rgb = px[..., :3]
        lum = rgb.max(axis=2)
        sat = (lum - rgb.min(axis=2)) / np.maximum(lum, 1e-4)
        # Dark or grey (the vignette behind many logos) counts as background.
        dark = ((lum < 0.09) | ((lum < 0.32) & (sat < 0.3))).astype(np.uint8)
        _count, labels = cv2.connectedComponents(dark, connectivity=4)
        border = set(np.unique(np.concatenate([labels[0], labels[-1], labels[:, 0], labels[:, -1]])))
        background = np.isin(labels, sorted(border - {0}))
        # Light over black: brightness is how much it covers; inside the logo
        # (not reachable from the edge) everything is solid.
        glow_a = np.clip((lum - 0.05) / 0.45, 0, 1) * np.clip((sat - 0.15) / 0.3, 0, 1)
        a = np.where(background, glow_a, 1.0).astype(np.float32)
        a = np.maximum(_blur(a, 0.8), glow_a)
        image = _to_image(np.minimum(rgb, a[..., None]), a)
        px = _rgba(image)
    box = Image.fromarray((px[..., 3] * 255).astype(np.uint8)).point(lambda v: 255 if v > 8 else 0).getbbox()
    return image.crop(box) if box else image


def _ease_out_back(x, s=1.4):
    x -= 1
    return x * x * ((s + 1) * x + s) + 1


def _ease_in(x):
    return x * x * x


def _place(canvas_rgb, canvas_a, sprite, cx, cy, scale=1.0, opacity=1.0, blur_x=0.0):
    """Draws a premultiplied float sprite centred at (cx, cy)."""
    if scale <= 0.01 or opacity <= 0.001:
        return
    sh, sw = sprite.shape[:2]
    tw, th = max(1, int(sw * scale)), max(1, int(sh * scale))
    img = cv2.resize(sprite, (tw, th), interpolation=cv2.INTER_AREA if scale < 1 else cv2.INTER_LINEAR)
    if blur_x >= 2:
        k = int(blur_x) | 1
        img = cv2.filter2D(img, -1, np.full((1, k), 1.0 / k, np.float32),
                           borderType=cv2.BORDER_CONSTANT)
    H, W = canvas_a.shape
    x0, y0 = round(cx - tw / 2), round(cy - th / 2)
    sx0, sy0 = max(0, -x0), max(0, -y0)
    dx0, dy0 = max(0, x0), max(0, y0)
    dx1, dy1 = min(W, x0 + tw), min(H, y0 + th)
    if dx1 <= dx0 or dy1 <= dy0:
        return
    part = img[sy0:sy0 + dy1 - dy0, sx0:sx0 + dx1 - dx0] * opacity
    a = part[..., 3]
    canvas_rgb[dy0:dy1, dx0:dx1] = part[..., :3] + canvas_rgb[dy0:dy1, dx0:dx1] * (1 - a[..., None])
    canvas_a[dy0:dy1, dx0:dx1] = a + canvas_a[dy0:dy1, dx0:dx1] * (1 - a)


def _premult(image):
    px = _rgba(image)
    px[..., :3] *= px[..., 3:4]
    return px


def _sheen(sprite, pos, width=0.07):
    """A diagonal band of light across the sprite at pos (0..1)."""
    h, w = sprite.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    band = (xx / w + yy / h * 0.35) - (pos * 1.6 - 0.3)
    light = np.exp(-(band / width) ** 2) * 0.5
    out = sprite.copy()
    out[..., :3] = np.clip(out[..., :3] + light[..., None] * sprite[..., 3:4], 0, 1)
    return out


def logo_stinger(logo, style="Slide Through", size=(1920, 1080), fps=30, seconds=1.4,
                 cover=True, color="Empatti Green", logo_width=0.55):
    """A logo animation over transparency. With `cover`, a band of colour
    fills the whole picture in the middle so the cut underneath is hidden."""
    W, H = size
    logo = prepare_logo(logo)
    watermark = style == "Corner Watermark"
    if watermark:
        cover, logo_width = False, 0.14 * min(1.0, H / W * 16 / 9)
    scale = W * logo_width / logo.width
    sprite = _premult(logo.resize((max(1, int(logo.width * scale)), max(1, int(logo.height * scale))),
                                  Image.Resampling.LANCZOS))
    accent = np.array(FRAME_COLORS.get(color, color), np.float32)
    total = max(2, round(seconds * fps))
    cx, cy = W / 2, H / 2
    flames = None
    if style == "Fire Burst":
        # Flames round the logo, looping twice over the clip, at half size
        # (they are soft; upscaling them costs nothing you can see).
        half = logo.resize((max(1, int(logo.width * scale / 2)), max(1, int(logo.height * scale / 2))),
                           Image.Resampling.LANCZOS)
        margin = max(8, half.width // 8)
        loop = max(2, total // 2)
        burst = []
        for frame in fire_frames(_padded_image(half, margin), loop, _fire_palette(color),
                                 seed=4, margins=margin, picture=False):
            fire = _premult(frame)
            burst.append(cv2.resize(fire, (fire.shape[1] * 2, fire.shape[0] * 2),
                                    interpolation=cv2.INTER_LINEAR))
        flames = burst
    trace = None
    if style == "Neon Reveal":
        pts, _ = outline(sprite[..., 3], 900)
        trace = pts + np.array([cx - sprite.shape[1] / 2, cy - sprite.shape[0] / 2], np.float32)
    for f in range(total):
        t = f / (total - 1)
        rgb = np.zeros((H, W, 3), np.float32)
        a = np.zeros((H, W), np.float32)
        if cover:
            _cover(rgb, a, t, accent)
        if watermark:
            # Sits in the top-right corner; a shine crosses it once per loop.
            mx = W - sprite.shape[1] / 2 - W * 0.025
            my = sprite.shape[0] / 2 + W * 0.025
            _place(rgb, a, _sheen(sprite, min(1.0, t * 2.2)), mx, my, opacity=0.9)
        elif style == "Punch In":
            _punch(rgb, a, sprite, t, cx, cy, accent)
        elif trace is not None:
            _neon(rgb, a, sprite, trace, t, cx, cy, accent)
        elif flames is not None:
            _burst(rgb, a, sprite, flames[f % len(flames)], t, cx, cy, 2 * margin)
        elif style == "Glitch":
            _glitch(rgb, a, sprite, t, cx, cy, f)
        else:
            _slide(rgb, a, sprite, t, cx, cy, W)
        yield _to_image(rgb, a)


@functools.lru_cache(maxsize=4)
def _panel_grid(H, W):
    """Per pixel: distance along the slanted wipe (int) and the panel shade."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = (xx + (H - yy) * 0.25).astype(np.int32)
    shade = (0.03 + 0.05 * (1 - yy[:, :1] / H))[..., None] * np.array([1, 1.1, 1.05], np.float32)
    return d, shade


def _cover(rgb, a, t, accent):
    """A slanted panel wipes in from the left, fills the picture, then wipes
    out to the right; a bright edge leads it."""
    H, W = a.shape
    d, shade = _panel_grid(H, W)
    span = W * 1.35
    enter = _ease_out_back(min(t / 0.32, 1.0), 0.6)
    leave = _ease_in(max((t - 0.68) / 0.32, 0.0))
    lead = -W * 0.3 + enter * span
    tail = -W * 0.3 + leave * span
    # Everything depends on the distance along the wipe only: work it out
    # once per distance and look it up per pixel.
    r = np.arange(int(W + H * 0.25) + 2, dtype=np.float32)
    inside_1d = np.clip((lead - r) / 3.0, 0, 1) * np.clip((r - tail) / 3.0, 0, 1)
    edge_1d = np.exp(-((r - lead) / 10.0) ** 2) + np.exp(-((r - tail) / 10.0) ** 2)
    inside = inside_1d[d]
    halo = _glow(edge_1d[d], 60)
    glow = _tonemap(halo[..., None] * accent * 1.2)
    rgb += shade * inside[..., None] + glow * (1 - inside[..., None] * 0.3)
    glow_a = _tonemap(halo * float(accent.max()) * 1.2)
    np.maximum(a, np.clip(np.maximum(inside, glow_a), 0, 1), out=a)


def _slide(rgb, a, sprite, t, cx, cy, W):
    travel = W * 0.75
    if t < 0.3:
        p = _ease_out_back(t / 0.3, 1.2)
        x = cx - travel * (1 - p)
        speed = travel * abs(_ease_out_back(min((t + 0.02) / 0.3, 1), 1.2) - p)
        _place(rgb, a, sprite, x, cy, blur_x=speed * 1.4)
    elif t < 0.72:
        hold = (t - 0.3) / 0.42
        lit = _sheen(sprite, hold)
        _place(rgb, a, lit, cx + hold * W * 0.01, cy, scale=1 + 0.03 * hold)
    else:
        p = _ease_in((t - 0.72) / 0.28)
        x = cx + W * 0.01 + travel * 1.3 * p
        speed = travel * 1.3 * (_ease_in(min((t - 0.70) / 0.28, 1)) - p + 0.02)
        _place(rgb, a, sprite, x, cy, scale=1.03, blur_x=abs(speed) * 1.6 + 1)


def _punch(rgb, a, sprite, t, cx, cy, accent):
    H, W = a.shape
    # Flash and a shock ring when the logo lands, behind it.
    if 0.22 <= t < 0.55:
        k = (t - 0.22) / 0.33
        yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
        r = np.hypot(xx - cx, (yy - cy) * 1.2)
        radius = W * (0.15 + 0.6 * k)
        ring = np.exp(-((r - radius) / (14 + 40 * k)) ** 2) * (1 - k)
        light = _tonemap(ring[..., None] * accent * 2.0 + max(0.0, 1 - k * 4) ** 2 * 0.3)
        rgb[:] = light + rgb * (1 - light.max(axis=2, keepdims=True))
        np.maximum(a, light.max(axis=2), out=a)
    if t < 0.25:
        p = t / 0.25
        _place(rgb, a, sprite, cx, cy, scale=2.4 - 1.4 * _ease_out_back(p, 1.0), opacity=min(1, p * 2))
    elif t < 0.75:
        hold = (t - 0.25) / 0.5
        shake = math.sin(hold * 90) * 6 * max(0, 1 - hold * 4)
        _place(rgb, a, _sheen(sprite, hold), cx + shake, cy, scale=1 + 0.02 * hold)
    else:
        p = (t - 0.75) / 0.25
        _place(rgb, a, sprite, cx, cy, scale=1.02 + 0.5 * _ease_in(p), opacity=1 - p)


def _neon(rgb, a, sprite, trace, t, cx, cy, accent):
    """A neon line draws the logo's outline, then the logo lights up inside it."""
    H, W = a.shape
    draw = min(1.0, t / 0.4)
    fade_out = max(0.0, (t - 0.8) / 0.2)
    fill = np.clip((t - 0.35) / 0.2, 0, 1) * (1 - fade_out)
    if fill > 0:
        _place(rgb, a, _sheen(sprite, (t - 0.35) / 0.45), cx, cy, opacity=fill)
    count = max(2, int(len(trace) * draw))
    line = np.zeros((H, W), np.float32)
    # Two pens start opposite each other, so the outline closes faster.
    half = len(trace) // 2
    for start in (0, half):
        part = np.roll(trace, -start, axis=0)[: max(2, count // 2)]
        cv2.polylines(line, [np.round(part * 16).astype(np.int32)], False, 1.0,
                      max(2, W // 640), cv2.LINE_AA, shift=4)
        if draw < 1:
            tip = part[-1]
            cv2.circle(line, (int(tip[0] * 16), int(tip[1] * 16)), max(4, W // 300) * 16, 1.0,
                       -1, cv2.LINE_AA, shift=4)
    strength = (1 - fade_out) * (1.0 if t < 0.55 else 0.55 + 0.45 * math.cos((t - 0.55) * 30) ** 2)
    light = _tonemap(_glow(line, W * 0.02)[..., None] * accent * 2.2 + line[..., None] * 0.8) * strength
    rgb[:] = light + rgb * (1 - light.max(axis=2, keepdims=True))
    np.maximum(a, light.max(axis=2), out=a)


def _padded_image(image, margin):
    out = Image.new("RGBA", (image.width + 2 * margin, image.height + 3 * margin))
    out.paste(image, (margin, 2 * margin))
    return out


def _fire_palette(color):
    """Fire in the accent's family: the Fire palette for warm accents."""
    name = {"Electric Blue": "Blue Fire", "Empatti Green": "Green Fire",
            "Death Knight Purple": "Purple Fire"}.get(color, "Fire")
    return FIRE_PALETTES[name]


def _burst(rgb, a, sprite, fire, t, cx, cy, margin):
    """Flames flare up, the logo rises out of them, both burn out at the end."""
    flare = min(1.0, t / 0.16) * (1 - max(0.0, (t - 0.8) / 0.2))
    # The fire picture is the logo's box with `margin` round it and twice
    # that above, so its centre sits `margin` above the logo's.
    _place(rgb, a, fire, cx, cy - margin, opacity=flare)
    show = np.clip(t / 0.16, 0, 1) * (1 - max(0.0, (t - 0.82) / 0.18))
    if show > 0:
        _place(rgb, a, _sheen(sprite, (t - 0.3) / 0.45), cx, cy, scale=0.94 + 0.06 * show,
               opacity=show)


def _glitch(rgb, a, sprite, t, cx, cy, frame):
    rng = np.random.default_rng(frame * 31 + 5)
    if t < 0.2:
        amount, opacity = 1 - t / 0.2, min(1, t / 0.1)
    elif t < 0.78:
        amount, opacity = (0.35 if rng.random() < 0.12 else 0.0), 1.0
    else:
        amount, opacity = (t - 0.78) / 0.22, 1 - (t - 0.78) / 0.22
    work = sprite.copy()
    if amount > 0:
        h = work.shape[0]
        for _ in range(int(3 + amount * 8)):
            y0 = int(rng.integers(0, h))
            y1 = min(h, y0 + int(rng.integers(4, max(6, h // 8))))
            work[y0:y1] = np.roll(work[y0:y1], int(rng.normal(0, 40 * amount)), axis=1)
        split = int(18 * amount) + 1
        red = np.roll(work, -split, axis=1)
        blue = np.roll(work, split, axis=1)
        work = work.copy()
        work[..., 0] = np.maximum(work[..., 0], red[..., 0])
        work[..., 2] = np.maximum(work[..., 2], blue[..., 2])
        work[..., 3] = np.maximum(work[..., 3], np.maximum(red[..., 3], blue[..., 3]) * 0.8)
    _place(rgb, a, work, cx, cy, opacity=opacity)


# ---------------------------------------------------------------- output


def write_frames(frames, folder, progress=None, total=None):
    """Saves frames as folder/%05d.png. `progress(done, total)` may return
    False to stop (raises InterruptedError)."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    count = 0
    for count, frame in enumerate(frames, 1):
        frame.save(folder / f"{count - 1:05d}.png", compress_level=1)
        if progress is not None and progress(count, total or count) is False:
            raise InterruptedError
    return folder, count
