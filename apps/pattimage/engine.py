"""Pattimage CPU compositor. The document owns immutable raster buffers."""

import json
import math
import os
import re
import tempfile
import zipfile
from dataclasses import dataclass, field, replace
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageChops, ImageColor, ImageEnhance, ImageFilter, ImageOps
from PySide6.QtCore import QPointF, Qt
from PySide6.QtGui import QColor, QFont, QFontMetrics, QFontMetricsF, QImage, QPainter

MODES = [
    "Normal",
    "Multiply",
    "Screen",
    "Overlay",
    "Plus",
    "Darken",
    "Lighten",
    "SoftLight",
    "HardLight",
    "Difference",
]
STYLES = {
    "Drop Shadow": {
        "color": "#000000",
        "opacity": 80,
        "angle": 45,
        "distance": 12,
        "spread": 2,
        "size": 12,
    },
    "Outer Glow": {"color": "#24ed93", "opacity": 90, "spread": 3, "size": 18},
    "Color Overlay": {"color": "#ffc047", "opacity": 100},
    "Gradient Overlay": {
        "color": "#ffd250",
        "end": "#ef443a",
        "opacity": 100,
        "angle": 90,
        "scale": 100,
        "type": "Linear",
        "midpoint": 50,
    },
    "Inner Shadow": {
        "color": "#000000",
        "opacity": 70,
        "angle": 45,
        "distance": 6,
        "choke": 0,
        "size": 6,
    },
    "Inner Glow": {
        "color": "#fffbbb",
        "opacity": 90,
        "size": 8,
        "choke": 1,
        "source": "Edge",
    },
    "Stroke": {"color": "#ffffff", "size": 4, "opacity": 100, "position": "Outside"},
}
# Light and lens effects from the Empatti brief (EMP-003). Appended after the
# original kinds so older documents keep their drawing order.
STYLES.update(
    {
        "Bloom": {"threshold": 60, "size": 14, "intensity": 160, "opacity": 85},
        "Light Sweep": {
            "color": "#ffffff",
            "angle": 30,
            "position": 50,
            "width": 14,
            "softness": 60,
            "opacity": 80,
        },
        "Rim Light": {"color": "#00e5ff", "angle": 45, "size": 6, "opacity": 90},
        "Vignette": {"color": "#000000", "size": 45, "softness": 60, "opacity": 75},
        "Directional Blur": {"angle": 0, "distance": 20, "opacity": 100},
    }
)
# Depth and lens effects (EMP-012). Bevel: `color` lights the side facing the
# light `angle`, `end` shades the far side. Radial Blur zooms out from a center
# given in % of the layer. Chromatic Aberration splits red and blue apart.
STYLES.update(
    {
        "Bevel & Emboss": {
            "color": "#ffffff",
            "end": "#000000",
            "angle": 120,
            "size": 8,
            "depth": 100,
            "opacity": 75,
        },
        "Radial Blur": {"amount": 20, "center_x": 50, "center_y": 50, "opacity": 100},
        "Chromatic Aberration": {"angle": 0, "distance": 4, "opacity": 100},
    }
)
# Energy effects (owner request 2026-12-16): lightning crackling round the
# layer's outline and flames rising from it, drawn behind the layer. `seed`
# picks another shape of the same effect.
STYLES.update(
    {
        "Lightning": {"color": "#40c0ff", "size": 18, "seed": 1, "opacity": 100},
        "Flames": {"color": "#ff6a00", "size": 60, "seed": 1, "opacity": 100},
    }
)
ENERGY_KINDS = {"Lightning", "Flames"}
for settings in STYLES.values():
    settings["blend"] = "Normal"
STYLES["Bloom"]["blend"] = "Screen"
STYLES["Light Sweep"]["blend"] = "Screen"
STYLES["Rim Light"]["blend"] = "Screen"
# Effects that draw only inside the layer's own pixels need no padding.
# (Only new kinds: the older kinds keep their padding so old documents draw
# exactly as before.)
INSIDE_ONLY = {"Light Sweep", "Rim Light", "Vignette", "Bevel & Emboss"}
LIGHT_KINDS = {"Bloom", "Light Sweep", "Rim Light", "Vignette"}
LENS_KINDS = {"Directional Blur", "Radial Blur", "Chromatic Aberration"}

# Optional effect settings added after project version 1 shipped. An effect
# without them draws exactly as before (the legacy value); new effects get the
# NEW_DEFAULTS. intensity: % gain on the glow's alpha (brightness / edge
# intensity); softness: blur radius as % of size; end: far color of a two-color
# glow (equal to color = one color).
OPTIONAL = {
    "Outer Glow": {"intensity": 100, "softness": 100, "end": None},
    "Inner Glow": {"intensity": 100, "softness": 100, "end": None},
}
NEW_DEFAULTS = {
    "Outer Glow": {"intensity": 160, "softness": 45},
    "Inner Glow": {"intensity": 130, "softness": 60},
}
OPTIONAL_LIMITS = {"intensity": (0, 360), "softness": (0, 100)}


def complete_effect(kind, fx, new=False):
    """The effect with every optional setting filled in (legacy values unless
    `new`), so editors can show them; drawing is unchanged for old effects."""
    out = dict(fx)
    for key, legacy in OPTIONAL.get(kind, {}).items():
        if key not in out:
            value = NEW_DEFAULTS.get(kind, {}).get(key, legacy) if new else legacy
            out[key] = out["color"] if key == "end" else value
    return out


def new_effect(kind):
    return complete_effect(kind, STYLES[kind], new=True)


# Glow presets from the Empatti brief, tuned for a 1280 x 720 canvas; other
# canvas sizes scale the size by height / 720 (`glow_preset`).
GLOW_PRESETS = {
    "Empatti Green": ("#39ff14", 22, 85),
    "Buff Green": ("#00ff66", 14, 95),
    "Nerf Red": ("#ff1838", 16, 95),
    "Legendary Gold": ("#ffe600", 20, 85),
    "Death Knight": ("#c400ff", 25, 90),
    "Ice Blue": ("#00e5ff", 20, 85),
    "Fire Orange": ("#ff6600", 24, 90),
}


def effect_kind(key):
    """A layer may hold several effects of one kind: "Outer Glow", "Outer Glow #2"."""
    return key.split(" #")[0]


def new_effect_key(effects, kind):
    if kind not in effects:
        return kind
    n = 2
    while f"{kind} #{n}" in effects:
        n += 1
    return f"{kind} #{n}"


def effect_order(effects, ordered):
    """Keys in drawing order. Older documents (ordered False) keep the fixed
    Photoshop-like order of kinds; instances of one kind keep their own order."""
    keys = list(effects)
    if ordered:
        return keys
    kinds = list(STYLES)
    return sorted(keys, key=lambda k: kinds.index(effect_kind(k)))


def quick_style(name, canvas_height=720):
    """One-click Empatti looks for a title or a character: the whole effect
    stack, in order, scaled like the glow presets."""
    k = canvas_height / 720

    def fx(kind, **values):
        out = new_effect(kind)
        out.update(values)
        for key in ("size", "distance", "spread", "choke"):
            if isinstance(out.get(key), int) and out[key] > 0:
                out[key] = max(1, round(out[key] * k))
        return out

    looks = {
        "Legendary Gold": [
            ("Drop Shadow", fx("Drop Shadow", distance=8, size=10)),
            ("Outer Glow", glow_preset("Legendary Gold", canvas_height)),
            ("Stroke", fx("Stroke", color="#2a1600", size=5)),
            ("Gradient Overlay", fx("Gradient Overlay", color="#fff3a0", end="#e08a00", angle=90)),
        ],
        "Empatti Neon": [
            ("Outer Glow", glow_preset("Empatti Green", canvas_height)),
            ("Outer Glow #2", fx("Outer Glow", color="#c8ffb0", size=6, spread=2)),
            ("Stroke", fx("Stroke", color="#04140a", size=4)),
        ],
        "Ice": [
            ("Drop Shadow", fx("Drop Shadow", color="#001830", distance=6, size=10)),
            ("Outer Glow", glow_preset("Ice Blue", canvas_height)),
            ("Stroke", fx("Stroke", color="#0a2a4a", size=4)),
            ("Gradient Overlay", fx("Gradient Overlay", color="#ffffff", end="#5fd8ff", angle=90)),
        ],
        "Fire": [
            ("Outer Glow", glow_preset("Fire Orange", canvas_height)),
            ("Flames", fx("Flames", size=36)),
            ("Stroke", fx("Stroke", color="#2a0600", size=4)),
            ("Gradient Overlay", fx("Gradient Overlay", color="#ffe066", end="#ff3a00", angle=90)),
        ],
        "Electric": [
            ("Outer Glow", glow_preset("Ice Blue", canvas_height)),
            ("Lightning", fx("Lightning", color="#40c0ff", size=24)),
            ("Stroke", fx("Stroke", color="#001a33", size=3)),
        ],
        "Death Knight": [
            ("Outer Glow", glow_preset("Death Knight", canvas_height)),
            ("Lightning", fx("Lightning", color="#c400ff", size=20)),
            ("Stroke", fx("Stroke", color="#12001e", size=4)),
        ],
    }
    return dict(looks[name])


QUICK_STYLES = ("Legendary Gold", "Empatti Neon", "Ice", "Fire", "Electric", "Death Knight")


def glow_preset(name, canvas_height=720):
    color, size, opacity = GLOW_PRESETS[name]
    fx = new_effect("Outer Glow")
    fx.update(
        color=color,
        end=color,
        opacity=opacity,
        size=max(1, round(size * canvas_height / 720)),
    )
    return fx


def check_size(w, h):
    if (
        type(w) is not int
        or type(h) is not int
        or not (0 < w <= 16384 and 0 < h <= 16384 and w * h <= 32_000_000)
    ):
        raise ValueError("Invalid dimensions or image exceeds the 32 MP working limit.")


def read_image(path, mode="RGBA"):
    with Image.open(path) as image:
        check_size(*image.size)
        return ImageOps.exif_transpose(image).convert(mode)


def qt(image):
    rgba = image.convert("RGBA") if image.mode != "RGBA" else image
    return QImage(
        rgba.tobytes(), *rgba.size, rgba.width * 4, QImage.Format_RGBA8888
    ).copy()


def pil(image):
    buf = image.convertToFormat(QImage.Format_RGBA8888)
    return Image.frombytes("RGBA", (buf.width(), buf.height()), bytes(buf.constBits()))


def rgba(color, mask):
    out = Image.new("RGBA", mask.size, color)
    out.putalpha(mask)
    return out


def _scale_alpha(image, opacity):
    """Apply layer opacity to an owned raster before compositing."""
    image.putalpha(image.getchannel("A").point(lambda a: a * opacity / 100))


def mix(base, top, mode="Normal", opacity=100):
    if mode == "Normal":
        if opacity != 100:
            top = top.copy()
            _scale_alpha(top, opacity)
        return Image.alpha_composite(base, top)
    dst = qt(base)
    with QPainter(dst) as painter:
        painter.setOpacity(opacity / 100)
        painter.setCompositionMode(getattr(QPainter, "CompositionMode_" + mode))
        painter.drawImage(0, 0, qt(top))
    return pil(dst)


def morph(mask, amount):
    if not amount:
        return mask
    r = min(256, abs(int(amount)))
    kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1, 2 * r + 1))
    op = cv2.dilate if amount > 0 else cv2.erode
    return Image.fromarray(
        op(np.asarray(mask), kernel, borderType=cv2.BORDER_CONSTANT, borderValue=0)
    )


def modify(mask, mode, radius):
    if mode == "Feather":
        return mask.filter(ImageFilter.GaussianBlur(radius))
    if mode == "Border":
        return ImageChops.subtract(morph(mask, radius), morph(mask, -radius))
    if mode == "Smooth":
        return morph(morph(mask, -radius), radius)
    return morph(mask, radius if mode == "Expand" else -radius)


def _trimmed(like, picture):
    """Trim the composite, whose pixels already include each layer's opacity."""
    box = picture.getbbox() or (0, 0, 1, 1)
    return Layer(like.name, picture.crop(box), x=box[0], y=box[1], blend=like.blend)


def gradient_mask(size, start, end, kind="Linear", reverse=False):
    """Photoshop's Gradient tool as a mask (L, canvas sized): full at
    `start`, clear at `end`; "Radial" spreads round `start`, "Reflected"
    both ways along the line, "Diamond" as a square turned 45 degrees."""
    w, h = size
    y, x = np.mgrid[:h, :w].astype("f4")
    (x0, y0), (x1, y1) = start, end
    dx, dy = x1 - x0, y1 - y0
    length = max(math.hypot(dx, dy), 1.0)
    if kind == "Radial":
        t = np.hypot(x - x0, y - y0) / length
    elif kind == "Diamond":
        ux, uy = dx / length, dy / length
        t = (np.abs((x - x0) * ux + (y - y0) * uy) + np.abs(-(x - x0) * uy + (y - y0) * ux)) / length
    else:
        t = ((x - x0) * dx + (y - y0) * dy) / (length * length)
        if kind == "Reflected":
            t = np.abs(t)
    t = np.clip(t, 0, 1)
    if not reverse:
        t = 1 - t
    return Image.fromarray(np.round(t * 255).astype("uint8"), "L")


def wand(image, xy, tolerance, contiguous=True):
    data = np.asarray(image)
    x, y = xy
    selected = np.max(np.abs(data.astype(np.int16) - data[y, x]), axis=2) <= tolerance
    if not data[y, x, 3]:
        selected = data[:, :, 3] <= tolerance
    values = selected.astype(np.uint8)
    if contiguous:
        cv2.floodFill(values, None, xy, 2)
        values = (values == 2).astype(np.uint8)
    return Image.fromarray(values * 255)


def gradient(size, fx):
    w, h = size
    y, x = np.ogrid[:h, :w]
    x, y = (x.astype("f") / max(w - 1, 1) - 0.5), (y.astype("f") / max(h - 1, 1) - 0.5)
    angle = math.radians(fx["angle"])
    u = (
        np.hypot(x, y) * 2
        if fx["type"] == "Radial"
        else x * math.cos(angle) + y * math.sin(angle) + 0.5
    )
    u = np.clip(u * 100 / fx["scale"], 0, 1)
    mid = fx["midpoint"] / 100
    t = np.where(u < mid, 0.5 * u / mid, 0.5 + 0.5 * (u - mid) / (1 - mid))
    return ImageOps.colorize(
        Image.fromarray((t * 255).astype("uint8")), fx["color"], fx["end"]
    ).convert("RGBA")


def _box_coords(alpha):
    """Pixel coordinates normalized to the layer's visible box: -0.5..0.5."""
    w, h = alpha.size
    x0, y0, x1, y1 = alpha.getbbox() or (0, 0, w, h)
    y, x = np.mgrid[:h, :w].astype("f")
    return (x - x0) / max(x1 - x0, 1) - 0.5, (y - y0) / max(y1 - y0, 1) - 0.5


def _mask(array, alpha):
    a = np.asarray(alpha, "f") / 255
    return Image.fromarray(np.clip(array * a * 255, 0, 255).astype("uint8"))


def motion_blur(image, angle, distance):
    if distance < 1:
        return image
    n = int(distance) * 2 + 1
    kernel = np.zeros((n, n), "f")
    c = n // 2
    theta = math.radians(angle)
    for t in np.linspace(-distance, distance, n * 2):
        kernel[round(c + t * math.sin(theta)), round(c + t * math.cos(theta))] = 1
    kernel /= kernel.sum()
    data = np.asarray(image, "f")
    a = data[..., 3:4] / 255
    rgb = cv2.filter2D(data[..., :3] * a, -1, kernel, borderType=cv2.BORDER_CONSTANT)
    alpha = cv2.filter2D(a[..., 0], -1, kernel, borderType=cv2.BORDER_CONSTANT)
    out = np.dstack([rgb / np.maximum(alpha, 1e-6)[..., None], alpha * 255])
    return Image.fromarray(np.clip(out, 0, 255).astype("uint8"), "RGBA")


def perspective(image, side, top, pixel=False):
    """The image drawn on a trapezoid of the same size: the right edge `side`%
    shorter (left edge if negative), the top edge `top`% narrower (bottom if
    negative). Premultiplied, so the edges get no dark fringe."""
    w, h = image.size
    s, t = side / 100, top / 100
    corners = np.float32([[0, 0], [w, 0], [w, h], [0, h]])
    q = corners.copy()
    # Shrink toward the middle of the edge.
    if s > 0:
        q[1, 1] += h * s / 2
        q[2, 1] -= h * s / 2
    elif s < 0:
        q[0, 1] -= h * s / 2
        q[3, 1] += h * s / 2
    if t > 0:
        q[0, 0] += w * t / 2
        q[1, 0] -= w * t / 2
    elif t < 0:
        q[3, 0] -= w * t / 2
        q[2, 0] += w * t / 2
    m = cv2.getPerspectiveTransform(corners, q)
    data = np.asarray(image, "f")
    a = data[..., 3:4] / 255
    pre = np.dstack([data[..., :3] * a, data[..., 3]])
    out = cv2.warpPerspective(pre, m, (w, h), flags=cv2.INTER_NEAREST if pixel else cv2.INTER_CUBIC,
                              borderMode=cv2.BORDER_CONSTANT)
    out = np.clip(out, 0, None)
    alpha = np.clip(out[..., 3:4], 0, 255) / 255
    rgb = out[..., :3] / np.maximum(alpha, 1e-6)
    return Image.fromarray(np.clip(np.dstack([rgb, alpha * 255]), 0, 255).astype("uint8"), "RGBA")


def cutout_mask(image, hint=None, iterations=5, feather=1.5):
    """A mask (L, 255 = keep) that separates a character from its background
    with OpenCV GrabCut, computed on this computer. `hint` (L, same size) marks
    where the subject is (a selection); without it the subject is assumed to
    be inside the picture, away from the edges. Transparent pixels stay out."""
    rgba = image.convert("RGBA")
    w, h = rgba.size
    if w < 8 or h < 8:
        raise ValueError("The layer is too small to cut out.")
    k = min(1.0, 640 / max(w, h))
    small = rgba.resize((max(8, round(w * k)), max(8, round(h * k))), Image.Resampling.LANCZOS)
    sw, sh = small.size
    rgb = np.ascontiguousarray(np.asarray(small.convert("RGB"))[..., ::-1])
    mask = np.full((sh, sw), cv2.GC_PR_BGD, np.uint8)
    box = hint.resize((sw, sh)).getbbox() if hint is not None else None
    if box is None:
        mx, my = max(1, round(sw * 0.04)), max(1, round(sh * 0.04))
        box = (mx, my, sw - mx, sh - my)
    x0, y0, x1, y1 = box
    if x1 - x0 < 4 or y1 - y0 < 4:
        raise ValueError("Select more of the character to cut it out.")
    mask[y0:y1, x0:x1] = cv2.GC_PR_FGD
    if hint is not None:
        inside = np.asarray(hint.resize((sw, sh)), np.uint8) > 127
        mask[~inside] = cv2.GC_BGD
    alpha = np.asarray(small.getchannel("A"))
    mask[alpha < 16] = cv2.GC_BGD
    if not (mask == cv2.GC_PR_FGD).any():
        raise ValueError("Nothing to cut out here.")
    bgd, fgd = np.zeros((1, 65), np.float64), np.zeros((1, 65), np.float64)
    cv2.grabCut(rgb, mask, None, bgd, fgd, iterations, cv2.GC_INIT_WITH_MASK)
    keep = np.where((mask == cv2.GC_FGD) | (mask == cv2.GC_PR_FGD), 255, 0).astype(np.uint8)
    # Keep the largest parts (drop small specks of background).
    count, labels, stats, _ = cv2.connectedComponentsWithStats(keep, 8)
    if count > 2:
        areas = stats[1:, cv2.CC_STAT_AREA]
        big = 1 + np.nonzero(areas >= max(areas.max() * 0.05, 4))[0]
        keep = np.where(np.isin(labels, big), 255, 0).astype(np.uint8)
    out = Image.fromarray(keep).resize((w, h), Image.Resampling.BILINEAR)
    if feather:
        out = out.filter(ImageFilter.GaussianBlur(feather))
    return ImageChops.multiply(out, rgba.getchannel("A").point(lambda a: 255 if a else 0))


def radial_blur(image, amount, cx, cy, steps=16):
    """Zoom blur: the average of the image scaled up to (1 + amount%) about
    the point (cx, cy), in premultiplied color so edges stay clean."""
    if amount < 1:
        return image
    data = np.asarray(image, "f")
    a = data[..., 3:4] / 255
    pre = np.dstack([data[..., :3] * a, a[..., 0] * 255])
    acc = np.zeros_like(pre)
    h, w = pre.shape[:2]
    for i in range(steps):
        s = 1 + amount / 100 * i / max(steps - 1, 1)
        m = np.float32([[s, 0, cx * (1 - s)], [0, s, cy * (1 - s)]])
        acc += cv2.warpAffine(pre, m, (w, h), flags=cv2.INTER_LINEAR,
                              borderMode=cv2.BORDER_CONSTANT)
    acc /= steps
    alpha = acc[..., 3:4] / 255
    out = np.dstack([acc[..., :3] / np.maximum(alpha, 1e-6), acc[..., 3:4]])
    return Image.fromarray(np.clip(out, 0, 255).astype("uint8"), "RGBA")


def chromatic(image, angle, distance):
    """Red moved one way, blue the other, green in place; alpha is the union."""
    if distance < 1:
        return image
    theta = math.radians(angle)
    dx, dy = distance * math.cos(theta), distance * math.sin(theta)
    data = np.asarray(image, "f")
    a = data[..., 3] / 255
    h, w = a.shape

    def moved(channel, sx, sy):
        m = np.float32([[1, 0, sx], [0, 1, sy]])
        return cv2.warpAffine(channel, m, (w, h), borderMode=cv2.BORDER_CONSTANT)

    red_a, blue_a = moved(a, dx, dy), moved(a, -dx, -dy)
    red = moved(data[..., 0] * a, dx, dy)
    blue = moved(data[..., 2] * a, -dx, -dy)
    green = data[..., 1] * a
    alpha = np.maximum(a, np.maximum(red_a, blue_a))
    safe = np.maximum(alpha, 1e-6)
    out = np.dstack([red / safe, green / safe, blue / safe, alpha * 255])
    return Image.fromarray(np.clip(out, 0, 255).astype("uint8"), "RGBA")


def bevel(fx, alpha):
    """Highlight and shadow layers lit from `angle` on a height map made by
    blurring the layer's alpha (rounded edges, flat middle)."""
    size = max(fx["size"], 1)
    height = cv2.GaussianBlur(np.asarray(alpha, "f") / 255, (0, 0), size / 2)
    gy, gx = np.gradient(height)
    theta = math.radians(fx["angle"])
    # Light comes from `angle` (0 = right, 90 = up); a slope facing it is lit.
    shade = -(gx * math.cos(theta) - gy * math.sin(theta)) * size * fx["depth"] / 100
    shade = np.clip(shade * 4, -1, 1)
    light = _mask(np.clip(shade, 0, 1), alpha)
    dark = _mask(np.clip(-shade, 0, 1), alpha)
    return rgba(fx["color"], light), rgba(fx["end"], dark)


def light_effect(name, fx, face, alpha):
    """The layer drawn by one light/lens effect, before blending onto `face`."""
    if name == "Bloom":
        lum = np.asarray(face.convert("L"), "f")
        t = fx["threshold"] * 255 / 100
        bright = np.clip((lum - t) / max(255 - t, 1), 0, 1)
        bright *= np.asarray(face.getchannel("A"), "f") / 255
        rgb = np.asarray(face.convert("RGB"), "f") * bright[..., None]
        sigma = max(fx["size"] / 2, 0.5)
        rgb = cv2.GaussianBlur(rgb, (0, 0), sigma)
        a = cv2.GaussianBlur(bright, (0, 0), sigma)
        rgb = rgb / np.maximum(a, 1e-6)[..., None]
        a = np.clip(a * fx["intensity"] / 100, 0, 1)
        out = np.dstack([np.clip(rgb, 0, 255), a * 255])
        return Image.fromarray(out.astype("uint8"), "RGBA")
    if name == "Directional Blur":
        return motion_blur(face, fx["angle"], fx["distance"])
    if name == "Radial Blur":
        box = alpha.getbbox() or (0, 0, *alpha.size)
        cx = box[0] + (box[2] - box[0]) * fx["center_x"] / 100
        cy = box[1] + (box[3] - box[1]) * fx["center_y"] / 100
        return radial_blur(face, fx["amount"], cx, cy)
    if name == "Chromatic Aberration":
        return chromatic(face, fx["angle"], fx["distance"])
    x, y = _box_coords(alpha)
    if name == "Light Sweep":
        theta = math.radians(fx["angle"])
        u = x * math.cos(theta) + y * math.sin(theta)
        center = fx["position"] / 100 - 0.5
        half = max(fx["width"], 1) / 200
        soft = half * fx["softness"] / 100
        d = np.abs(u - center)
        band = np.clip((half - d) / max(soft, 1e-3), 0, 1) if soft else (d <= half) * 1.0
        return rgba(fx["color"], _mask(band, alpha))
    if name == "Rim Light":
        theta = math.radians(fx["angle"])
        d = fx["size"]
        shifted = Image.new("L", alpha.size, 0)
        shifted.paste(alpha, (round(-d * math.cos(theta)), round(d * math.sin(theta))))
        rim = ImageChops.subtract(alpha, shifted).filter(
            ImageFilter.GaussianBlur(max(d / 3, 0.5)))
        return rgba(fx["color"], ImageChops.multiply(rim, alpha))
    # Vignette: darkens (or tints) toward the layer's edges.
    r = np.hypot(x, y) * 2  # 0 at the center, 1 at the middle of the edges
    start = 1 - fx["size"] / 100
    soft = max(fx["softness"] / 100, 1e-3)
    v = np.clip((r - start) / soft, 0, 1)
    return rgba(fx["color"], _mask(v, alpha))


def energy(name, fx, image):
    """Lightning or flames round the layer's outline (one still frame)."""
    from .animated_fx import electric_frames, fire_frames, palette_from_color

    if image.getchannel("A").getbbox() is None:
        return Image.new("RGBA", image.size)
    try:
        if name == "Lightning":
            rgb = ImageColor.getrgb(fx["color"])[:3]
            color = tuple(c / 255 for c in rgb)
            frames = electric_frames(image, 1, color, 1.0, seed=fx["seed"], pad=0,
                                     start=fx["seed"] * 7, picture=False,
                                     scale=max(fx["size"], 2) * 18)
        else:
            frames = fire_frames(image, 1, palette_from_color(fx["color"]), seed=fx["seed"],
                                 margins=max(fx["size"] // 2, 4), height=1.0, picture=False)
        out = next(frames)
    except ValueError:
        return Image.new("RGBA", image.size)
    # Fade to nothing at the edges of the room around the layer, so a wide
    # glow never ends in a hard line.
    h, w = out.height, out.width
    edge = max(4, min(w, h) // 12)
    ramp_x = np.clip(np.minimum(np.arange(w), np.arange(w)[::-1]) / edge, 0, 1)
    ramp_y = np.clip(np.minimum(np.arange(h), np.arange(h)[::-1]) / edge, 0, 1)
    a = np.asarray(out.getchannel("A"), "f") * ramp_y[:, None] * ramp_x[None, :]
    out.putalpha(Image.fromarray(a.astype("uint8")))
    return out


def glow_color(fx, mask):
    """Solid color, or for a two-color glow `color` where the glow is strong
    (near the edge) fading to `end` where it is weak (far out)."""
    end = fx.get("end")
    if not end or end.lower() == fx["color"].lower():
        return rgba(fx["color"], mask)
    near = Image.new("RGB", mask.size, fx["color"])
    far = Image.new("RGB", mask.size, end)
    out = Image.composite(near, far, mask).convert("RGBA")
    out.putalpha(mask)
    return out


def style(image, effects, fill, ordered=False):
    alpha = image.getchannel("A")
    back = Image.new("RGBA", image.size)
    face = rgba("#000000", alpha)
    face.paste(image)
    face.putalpha(alpha.point(lambda a: a * fill / 100))
    for key in effect_order(effects, ordered):
        fx = effects[key]
        if not fx.get("on", True):
            continue
        name = effect_kind(key)
        opacity, mode = fx["opacity"], fx["blend"]
        if name in LIGHT_KINDS:
            face = mix(face, light_effect(name, fx, face, alpha), mode, opacity)
            continue
        if name == "Bevel & Emboss":
            light, dark = bevel(fx, alpha)
            face = mix(face, light, "Screen" if mode == "Normal" else mode, opacity)
            face = mix(face, dark, "Multiply" if mode == "Normal" else mode, opacity)
            continue
        if name in LENS_KINDS:
            blurred = light_effect(name, fx, face, alpha)
            face = Image.blend(face, blurred, opacity / 100) if opacity < 100 else blurred
            continue
        if name in ENERGY_KINDS:
            back = mix(back, energy(name, fx, image), mode, opacity)
            continue
        r = fx.get("size", 0)
        if name == "Stroke":
            outside = {"Inside": 0, "Center": (r + 1) // 2, "Outside": r}[
                fx["position"]
            ]
            mask = ImageChops.subtract(morph(alpha, outside), morph(alpha, outside - r))
        elif "Overlay" in name:
            overlay = (
                gradient(image.size, fx)
                if name.startswith("Gradient")
                else Image.new("RGBA", image.size, fx["color"])
            )
            overlay.putalpha(alpha)
            face = mix(face, overlay, mode, opacity)
            continue
        else:
            inner = name.startswith("Inner")
            mask = ImageOps.invert(alpha) if inner else alpha
            if "Shadow" in name:
                theta = math.radians(fx["angle"])
                d = fx["distance"]
                shifted = Image.new("L", mask.size, 255 if inner else 0)
                shifted.paste(
                    mask, (round(d * math.cos(theta)), round(d * math.sin(theta)))
                )
                mask = shifted
            softness = fx.get("softness", 100)
            mask = morph(mask, fx.get("spread", fx.get("choke", 0)))
            if softness:
                mask = mask.filter(ImageFilter.GaussianBlur(r * softness / 100))
            gain = fx.get("intensity", 100)
            if gain != 100:
                mask = mask.point(lambda a, g=gain / 100: min(255, round(a * g)))
            if inner:
                if fx.get("source") == "Center":
                    mask = ImageOps.invert(mask)
                mask = ImageChops.multiply(alpha, mask)
            else:
                back = mix(back, glow_color(fx, mask), mode, opacity)
                continue
        face = mix(face, glow_color(fx, mask), mode, opacity)
    return Image.alpha_composite(back, face)


@dataclass(frozen=True, eq=False)
class Layer:
    name: str
    image: Image.Image | None = None
    text: str = ""
    font: str = "Arial"
    size: int = 96
    bold: bool = True
    italic: bool = False
    spacing: int = 0
    leading: int = 0
    align: str = "Center"
    color: str = "#ffffff"
    x: int = 0
    y: int = 0
    width: int = 0
    height: int = 0
    angle: int = 0
    flip_x: bool = False
    flip_y: bool = False
    pixel: bool = False
    opacity: int = 100
    fill: int = 100
    blend: str = "Normal"
    visible: bool = True
    locked: bool = False
    effects: dict = field(default_factory=dict)
    enabled: bool = True
    # True when the user ordered the effects (Layer Style dialog); older
    # documents draw the kinds in the fixed order.
    ordered: bool = False
    # Text only: the widest the text may be (0 = no limit). Longer text gets
    # a smaller font instead of being cut (long player names).
    fit_width: int = 0
    # Text only: words drawn in their own color ({"BUFF": "#24ed93"}); the
    # match ignores case and the punctuation around the word.
    word_colors: dict = field(default_factory=dict)
    # Perspective in % (-80..80): `perspective` shrinks the right edge
    # (negative: the left), `tilt` the top edge (negative: the bottom), so a
    # title can lean into the distance. 0 = flat (older documents).
    perspective: int = 0
    tilt: int = 0
    # Linked copies share this id ("" = independent): a text or style change
    # on one is made on all of them; place, size, angle, visibility and lock
    # stay each layer's own.
    link: str = ""
    mask: Image.Image | None = None
    masked: bool = True
    brightness: int = 100
    contrast: int = 100
    saturation: int = 100
    blur: int = 0

    def source(self):
        if self.image is not None:
            return self.image
        lines = self.text.split("\n")
        size = self.size
        while True:
            font = QFont(self.font)
            font.setPixelSize(size)
            font.setBold(self.bold)
            font.setItalic(self.italic)
            font.setLetterSpacing(QFont.AbsoluteSpacing, self.spacing)
            fm = QFontMetrics(font)
            widest = max(fm.horizontalAdvance(s) for s in lines)
            if not self.fit_width or widest <= self.fit_width or size <= 6:
                break
            size = max(6, min(size - 1, int(size * self.fit_width / widest)))
        step = fm.height() + self.leading
        w = widest + size
        h = step * len(lines) + size
        check_size(w, h)
        buf = QImage(w, h, QImage.Format_RGBA8888)
        buf.fill(Qt.transparent)
        colors = {k.casefold(): v for k, v in self.word_colors.items()}
        exact = QFontMetricsF(font)
        with QPainter(buf) as p:
            p.setFont(font)
            p.setPen(QColor(self.color))
            for i, line in enumerate(lines):
                left = size // 2 + round(
                    (w - size - fm.horizontalAdvance(line))
                    * {"Left": 0, "Center": 0.5, "Right": 1}[self.align]
                )
                base = size // 2 + fm.ascent() + step * i
                if not colors:
                    p.drawText(left, base, line)
                    continue
                # Word by word; each piece starts where the line's own layout
                # puts it, so kerning and spacing match the one-color text.
                for match in re.finditer(r"\S+", line):
                    word = match.group()
                    key = word.strip(WORD_PUNCTUATION).casefold()
                    p.setPen(QColor(colors.get(key, self.color)))
                    x = left + exact.horizontalAdvance(line[: match.start()])
                    p.drawText(QPointF(x, base), word)
        out = pil(buf)
        return out.crop(out.getbbox() or (0, 0, 1, 1))

    def render(self, styled=True):
        image = self.source()
        if self.mask is not None and self.masked:
            image = image.copy()
            image.putalpha(
                ImageChops.multiply(image.getchannel("A"), self.mask.resize(image.size))
            )
        if self.flip_x:
            image = ImageOps.mirror(image)
        if self.flip_y:
            image = ImageOps.flip(image)
        w, h = self.width or image.width, self.height or image.height
        check_size(w, h)
        if image.size != (w, h):
            image = image.resize(
                (w, h),
                Image.Resampling.NEAREST if self.pixel else Image.Resampling.LANCZOS,
            )
        if self.perspective or self.tilt:
            image = perspective(image, self.perspective, self.tilt, self.pixel)
        if self.angle:
            # Check the expanded bounds before Pillow allocates a rotated raster.
            a = math.radians(self.angle)
            c, s = abs(math.cos(a)), abs(math.sin(a))
            check_size(math.ceil(w*c + h*s), math.ceil(w*s + h*c))
            image = image.rotate(
                -self.angle,
                expand=True,
                resample=Image.Resampling.NEAREST
                if self.pixel
                else Image.Resampling.BICUBIC,
            )
        x, y = self.x + (w - image.width) // 2, self.y + (h - image.height) // 2
        if styled:
            for kind, value in [
                (ImageEnhance.Brightness, self.brightness),
                (ImageEnhance.Contrast, self.contrast),
                (ImageEnhance.Color, self.saturation),
            ]:
                if value != 100:
                    image = kind(image).enhance(value / 100)
            if self.blur:
                image = image.filter(ImageFilter.GaussianBlur(self.blur))
            effects = self.effects if self.enabled else {}
            if effects or self.fill != 100:
                pad = max(
                    (
                        f.get("size", 0) * 3
                        + f.get("distance", 0)
                        + f.get("amount", 0) * max(image.size) // 200
                        + f.get("spread", 0)
                        + 2
                        for k, f in effects.items()
                        if effect_kind(k) not in INSIDE_ONLY
                    ),
                    default=0,
                )
                check_size(image.width + pad * 2, image.height + pad * 2)
                image = style(
                    ImageOps.expand(image, pad), effects, self.fill, self.ordered
                )
                x, y = x - pad, y - pad
        return image, (x, y)

    def on_canvas(self, size, styled=False):
        result = Image.new("RGBA", size)
        image, pos = self.render(styled)
        result.paste(image, pos)
        return result

    def mask_from_canvas(self, mask):
        source = self.source()
        w, h = self.width or source.width, self.height or source.height
        if self.angle:
            rotated = Image.new("L", (w, h)).rotate(-self.angle, expand=True)
            x, y = self.x + (w - rotated.width) // 2, self.y + (h - rotated.height) // 2
            mask = mask.crop((x, y, x + rotated.width, y + rotated.height)).rotate(
                self.angle, expand=True
            )
            x, y = (mask.width - w) // 2, (mask.height - h) // 2
        else:
            x, y = self.x, self.y
        mask = mask.crop((x, y, x + w, y + h))
        if self.flip_x:
            mask = ImageOps.mirror(mask)
        if self.flip_y:
            mask = ImageOps.flip(mask)
        return mask.resize(
            source.size,
            Image.Resampling.NEAREST if self.pixel else Image.Resampling.BILINEAR,
        )


# What linked copies share (Document.update).
LINKED = frozenset({
    "text", "font", "size", "bold", "italic", "spacing", "leading", "align", "color",
    "fit_width", "word_colors", "perspective", "tilt", "effects", "enabled", "ordered",
    "fill", "blend", "opacity", "brightness", "contrast", "saturation", "blur",
})

WORD_PUNCTUATION = ".,;:!?\"'()[]{}<>«»“”‘’-–—…"


def parse_word_colors(text):
    """'BUFF=#24ed93, NERF=#ef443a' -> {"BUFF": "#24ed93", "NERF": "#ef443a"}."""
    out = {}
    for part in text.split(","):
        if not part.strip():
            continue
        word, sep, color = part.rpartition("=")
        word, color = word.strip(), color.strip()
        if not sep or not word or " " in word:
            raise ValueError(f"Write each word as WORD=#color (not \u201c{part.strip()}\u201d).")
        ImageColor.getrgb(color)
        out[word] = color
    return out


def format_word_colors(colors):
    return ", ".join(f"{w}={c}" for w, c in colors.items())


def validate(layer):
    if (
        not isinstance(layer.name, str)
        or not isinstance(layer.text, str)
        or len(layer.text) > 5000
    ):
        raise ValueError("Invalid layer text")
    if layer.blend not in MODES or layer.align not in ("Left", "Center", "Right"):
        raise ValueError("Invalid blend or alignment")
    for k, v in vars(Layer("")).items():
        value = getattr(layer, k)
        if v is not None and type(value) is not type(v):
            raise ValueError("Invalid layer field " + k)
        if type(v) is int and abs(value) > 65536:
            raise ValueError("Invalid layer number")
    if not (
        1 <= layer.size <= 1000
        and 0 <= layer.blur <= 128
        and layer.leading >= 0
        and 0 <= layer.opacity <= 100
        and 0 <= layer.fill <= 100
        and 0 <= layer.spacing <= 200
        and 0 <= layer.fit_width <= 16384
        and -80 <= layer.perspective <= 80
        and -80 <= layer.tilt <= 80
    ):
        raise ValueError("Invalid layer values")
    ImageColor.getrgb(layer.color)
    if len(layer.link) > 64:
        raise ValueError("Invalid link")
    if len(layer.word_colors) > 100:
        raise ValueError("Too many word colors")
    for word, color in layer.word_colors.items():
        if not (isinstance(word, str) and isinstance(color, str) and 0 < len(word) <= 100):
            raise ValueError("Invalid word color")
        ImageColor.getrgb(color)
    for full, fx in layer.effects.items():
        name, _, number = full.partition(" #")
        if (
            not isinstance(fx, dict)
            or name not in STYLES
            or (number and not (number.isdigit() and 2 <= int(number) <= 99))
        ):
            raise ValueError("Invalid style")
        optional = OPTIONAL.get(name, {})
        if (
            not STYLES[name].keys() <= set(fx) <= {"on", *STYLES[name], *optional}
            or fx["blend"] not in MODES
        ):
            raise ValueError("Invalid style")
        if type(fx.get("on", True)) is not bool:
            raise ValueError("Invalid effect value")
        for key, value in fx.items():
            if key == "on":
                continue
            if key in optional and key not in STYLES[name]:
                if key == "end":
                    if not isinstance(value, str):
                        raise ValueError("Invalid effect value")
                    ImageColor.getrgb(value)
                else:
                    lo, hi = OPTIONAL_LIMITS[key]
                    if type(value) is not int or not lo <= value <= hi:
                        raise ValueError("Invalid effect range")
                continue
            if type(value) is not type(STYLES[name][key]):
                raise ValueError("Invalid effect value")
            if key in ("color", "end"):
                ImageColor.getrgb(value)
            if type(value) is int and not (0 <= value <= 360):
                raise ValueError("Invalid effect range")
            if (key == "scale" and not value) or (
                key == "midpoint" and not 0 < value < 100
            ):
                raise ValueError("Invalid gradient")
    layer.render(False)


def file_signature(path):
    info = Path(path).stat()
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns


def atomic(path, writer, expected=None):
    path = Path(path)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        pending = Path(temp.name)
    try:
        writer(pending)
        if expected is not None:
            try:
                unchanged = file_signature(path) == expected
            except FileNotFoundError:
                unchanged = False
            if not unchanged:
                raise ValueError(
                    "This project was changed or moved outside this window. "
                    "Use Save As to preserve your edits in a separate file."
                )
        os.replace(pending, path)
    finally:
        pending.unlink(missing_ok=True)


class Document:
    def __init__(self, size, layers=()):
        check_size(*size)
        self.size = tuple(size)
        self.layers = tuple(layers)
        self.index = len(layers) - 1
        self.selection = None
        self.undo_stack = []
        self.redo_stack = []
        self.undo_labels = []
        self.redo_labels = []
        self.cache = {}
        self.saved = None

    @property
    def layer(self):
        return self.layers[self.index] if self.index >= 0 else None

    def state(self):
        return self.size, self.layers, self.index, self.selection

    def checkpoint(self, state=None, label="Edit"):
        self.undo_stack.append(state or self.state())
        self.undo_labels.append(label)
        self.redo_stack.clear()
        self.redo_labels.clear()
        seen = set()
        used = 0
        for i, (_, layers, _, mask) in enumerate(reversed(self.undo_stack)):
            for image in [mask] + [
                value for layer in layers for value in (layer.image, layer.mask)
            ]:
                if image and id(image) not in seen:
                    used += image.width * image.height * len(image.getbands())
                    seen.add(id(image))
            if used > 512 * 1024**2 or i >= 99:
                cut = len(self.undo_stack) - max(1, i)
                del self.undo_stack[:cut]
                del self.undo_labels[:cut]
                break

    def history(self, redo=False):
        src, dst = (
            (self.redo_stack, self.undo_stack)
            if redo
            else (self.undo_stack, self.redo_stack)
        )
        names, other = (
            (self.redo_labels, self.undo_labels)
            if redo
            else (self.undo_labels, self.redo_labels)
        )
        if src:
            dst.append(self.state())
            self.size, self.layers, self.index, self.selection = src.pop()
            other.append(names.pop() if names else "Edit")

    def steps(self):
        """History panel rows, oldest first, and the row of the current state.

        Row 0 is the state before the oldest kept edit; each later row names
        the edit that produced it. Rows after the current one can be redone.
        """
        labels = ["Open"] + self.undo_labels + list(reversed(self.redo_labels))
        return labels, len(self.undo_labels)

    def jump(self, row):
        """Undo or redo until the state of History row `row` is current."""
        _, current = self.steps()
        while current > row and self.undo_stack:
            self.history()
            current -= 1
        while current < row and self.redo_stack:
            self.history(True)
            current += 1

    def update(self, **changes):
        layers = list(self.layers)
        layer = self.layer
        layers[self.index] = replace(layer, **changes)
        shared = {k: v for k, v in changes.items() if k in LINKED}
        if layer.link and shared:
            for i, other in enumerate(layers):
                if i != self.index and other.link == layer.link and not other.locked:
                    layers[i] = replace(other, **shared)
        self.layers = tuple(layers)

    def linked(self, layer):
        """How many other layers share `layer`'s link."""
        return sum(1 for other in self.layers if layer.link and other is not layer
                   and other.link == layer.link)

    def add(self, layer):
        self.index += 1
        self.layers = self.layers[: self.index] + (layer,) + self.layers[self.index :]

    def select(self, mask, mode="New"):
        if self.selection is None or mode == "New":
            self.selection = mask
        else:
            op = {
                "Add": ImageChops.lighter,
                "Subtract": ImageChops.subtract,
                "Intersect": ImageChops.darker,
            }[mode]
            self.selection = op(self.selection, mask)

    def delete_pixels(self):
        if self.selection is None or not self.layer or self.layer.locked:
            return
        mask = ImageOps.invert(self.layer.mask_from_canvas(self.selection))
        if self.layer.image is None:
            if self.layer.mask is not None and self.layer.masked:
                mask = ImageChops.multiply(mask, self.layer.mask.resize(mask.size))
            self.update(mask=mask, masked=True)
        else:
            image = self.layer.image.copy()
            image.putalpha(ImageChops.multiply(image.getchannel("A"), mask))
            self.update(image=image)

    def crop(self, box):
        left, top, right, bottom = box
        check_size(right - left, bottom - top)
        self.size = right - left, bottom - top
        self.layers = tuple(replace(l, x=l.x - left, y=l.y - top) for l in self.layers)
        self.selection = None

    # Image menu (Photoshop's Image Size, Canvas Size, Image Rotation)
    def canvas_size(self, width, height, anchor=(0.5, 0.5)):
        """A bigger or smaller canvas; the picture stays at `anchor` (0..1 of
        the free space: (0.5, 0.5) keeps it centred)."""
        check_size(width, height)
        dx = round((width - self.size[0]) * anchor[0])
        dy = round((height - self.size[1]) * anchor[1])
        self.size = width, height
        self.layers = tuple(replace(l, x=l.x + dx, y=l.y + dy) for l in self.layers)
        self.selection = None

    def image_size(self, width, height):
        """Resamples the whole picture: every layer scales with the canvas."""
        check_size(width, height)
        sx, sy = width / self.size[0], height / self.size[1]
        layers = []
        for l in self.layers:
            source = l.source()
            w, h = l.width or source.width, l.height or source.height
            layers.append(replace(l, x=round(l.x * sx), y=round(l.y * sy),
                                  width=max(1, round(w * sx)), height=max(1, round(h * sy))))
        self.size = width, height
        self.layers = tuple(layers)
        self.selection = None

    def rotate(self, turn):
        """Turns the canvas by 90, 180 or 270 degrees clockwise."""
        turn %= 360
        if turn not in (90, 180, 270):
            return
        W, H = self.size
        layers = []
        for l in self.layers:
            source = l.source()
            w, h = l.width or source.width, l.height or source.height
            cx, cy = l.x + w / 2, l.y + h / 2
            cx, cy = {90: (H - cy, cx), 180: (W - cx, H - cy), 270: (cy, W - cx)}[turn]
            layers.append(replace(l, x=round(cx - w / 2), y=round(cy - h / 2),
                                  angle=(l.angle + turn + 180) % 360 - 180))
        if turn != 180:
            self.size = H, W
        self.layers = tuple(layers)
        if self.selection is not None:
            self.selection = self.selection.transpose(
                {90: Image.Transpose.ROTATE_270, 180: Image.Transpose.ROTATE_180,
                 270: Image.Transpose.ROTATE_90}[turn])

    def flip(self, horizontal=True):
        """Mirrors the whole canvas (Image > Image Rotation > Flip Canvas)."""
        W, H = self.size
        layers = []
        for l in self.layers:
            source = l.source()
            w, h = l.width or source.width, l.height or source.height
            if horizontal:
                layers.append(replace(l, x=W - l.x - w, flip_x=not l.flip_x, angle=-l.angle))
            else:
                layers.append(replace(l, y=H - l.y - h, flip_y=not l.flip_y, angle=-l.angle))
        self.layers = tuple(layers)
        if self.selection is not None:
            self.selection = (ImageOps.mirror if horizontal else ImageOps.flip)(self.selection)

    def merge_down(self):
        """Merges the current layer into the one below (Ctrl+E): the result is
        one pixel layer that keeps the lower layer's name and blending."""
        i = self.index
        if i < 1:
            return False
        top, low = self.layers[i], self.layers[i - 1]
        if low.visible and low.opacity:
            base = low.on_canvas(self.size, styled=True)
            if low.opacity != 100:
                _scale_alpha(base, low.opacity)
        else:
            base = Image.new("RGBA", self.size)
        if top.visible:
            base = mix(base, top.on_canvas(self.size, styled=True), top.blend, top.opacity)
        merged = _trimmed(low, base)
        self.layers = self.layers[: i - 1] + (merged,) + self.layers[i + 1 :]
        self.index = i - 1
        return True

    def merge_visible(self):
        """Merges every visible layer into one (Shift+Ctrl+E); hidden layers
        stay as they are."""
        shown = [i for i, l in enumerate(self.layers) if l.visible]
        if len(shown) < 2:
            return False
        picture = self.render()
        merged = _trimmed(Layer("Merged"), picture)
        keep = [l for l in self.layers if not l.visible]
        self.layers = tuple(keep) + (merged,)
        self.index = len(self.layers) - 1
        return True

    def render(self):
        output = Image.new("RGBA", self.size)
        current = {}
        remaining = 256 * 1024**2
        for layer in self.layers:
            if not layer.visible:
                continue
            image, pos = self.cache.get(layer) or layer.render()
            if image.width * image.height * 4 <= remaining:
                current[layer] = (image, pos)
                remaining -= image.width * image.height * 4
            if layer.blend == "Normal" and layer.opacity == 100:
                output.alpha_composite(image, pos)
            else:
                top = Image.new("RGBA", self.size)
                top.paste(image, pos)
                output = mix(output, top, layer.blend, layer.opacity)
        self.cache = current
        return output

    def save(self, path, recovery=False, expected=None):
        def write(temp):
            with zipfile.ZipFile(temp, "w") as archive:
                layers = []
                for i, layer in enumerate(self.layers):
                    validate(layer)
                    data = vars(layer).copy()
                    for key in ("image", "mask"):
                        if data[key] is not None:
                            entry = f"{i}-{key}.png"
                            with archive.open(entry, "w") as handle:
                                data[key].save(handle, "PNG")
                            data[key] = entry
                    layers.append(data)
                preview = self.render()
                preview.thumbnail((320, 180))
                with archive.open("preview.png", "w") as handle:
                    preview.save(handle, "PNG")
                archive.writestr(
                    "document.json",
                    json.dumps({"version": 1, "size": self.size, "layers": layers}),
                )
            Document.load(temp)

        atomic(path, write, expected)
        if not recovery:
            self.saved = (self.size, self.layers)

    @classmethod
    def load(cls, path):
        with zipfile.ZipFile(path) as archive:
            if archive.getinfo("document.json").file_size > 8 * 1024**2:
                raise ValueError("Oversized manifest")
            data = json.loads(archive.read("document.json"))
            if data["version"] != 1:
                raise ValueError("Unknown project version")
            check_size(*data["size"])
            layers = []
            remaining = 1024**3
            for i, obj in enumerate(data["layers"]):
                for key, mode in (("image", "RGBA"), ("mask", "L")):
                    entry = obj[key]
                    if entry is not None:
                        if (
                            entry != f"{i}-{key}.png"
                            or archive.getinfo(entry).file_size > 150 * 1024**2
                        ):
                            raise ValueError("Invalid image member")
                        with archive.open(entry) as handle:
                            obj[key] = read_image(handle, mode)
                        remaining -= obj[key].width * obj[key].height * len(mode)
                        if remaining < 0:
                            raise ValueError("Project exceeds the decoded image budget")
                layer = Layer(**obj)
                validate(layer)
                layers.append(layer)
            result = cls(data["size"], layers)
            result.saved = (result.size, result.layers)
            return result

    def export(
        self, path, size=None, quality=95, background="#ffffff", transparent=True
    ):
        kind = {".png": "PNG", ".jpg": "JPEG", ".jpeg": "JPEG", ".webp": "WEBP"}[
            Path(path).suffix.lower()
        ]
        image = self.render()
        if size and size != self.size:
            check_size(*size)
            image = image.resize(size, Image.Resampling.LANCZOS)
        if kind == "JPEG" or not transparent:
            base = Image.new("RGB", image.size, background)
            base.paste(image, mask=image.getchannel("A"))
            image = base
        atomic(
            path, lambda temp: image.save(temp, kind, quality=quality, subsampling=0)
        )


def export_sizes(image, size=None, quality=95, background="#ffffff", transparent=True):
    """Bytes each format would take (PNG, JPEG, WebP), by encoding in memory
    exactly as `Document.export` does."""
    import io

    if size and tuple(size) != image.size:
        image = image.resize(tuple(size), Image.Resampling.LANCZOS)
    flat = Image.new("RGB", image.size, background)
    flat.paste(image, mask=image.getchannel("A"))
    out = {}
    for kind in ("PNG", "JPEG", "WEBP"):
        buffer = io.BytesIO()
        source = flat if kind == "JPEG" or not transparent else image
        source.save(buffer, kind, quality=quality, subsampling=0)
        out[kind] = buffer.tell()
    return out


def human_size(n):
    return f"{n / 1024:.0f} KB" if n < 1024 * 1024 else f"{n / 1024 / 1024:.1f} MB"


def thumbnail_preview(image, width, badge="12:34", safe=False):
    """How a 16:9 thumbnail looks in a YouTube list at `width` px: scaled to
    width x width*9/16, with an optional duration badge bottom right and the
    title safe area. Preview only: nothing here goes into exports."""
    from PySide6.QtCore import QRectF

    height = round(width * 9 / 16)
    thumb = image.convert("RGBA").resize((width, height), Image.Resampling.LANCZOS)
    base = Image.new("RGBA", thumb.size, (15, 15, 15, 255))
    base.alpha_composite(thumb)
    if not badge and not safe:
        return base
    buf = qt(base)
    with QPainter(buf) as p:
        p.setRenderHint(QPainter.Antialiasing)
        if safe:
            # Keep titles inside the middle 90 % and away from the badge.
            pen = p.pen()
            pen.setColor(QColor(0, 229, 255, 200))
            pen.setStyle(Qt.DashLine)
            p.setPen(pen)
            p.drawRect(QRectF(width * 0.05, height * 0.05, width * 0.9, height * 0.9))
        if badge:
            font = QFont("Arial")
            font.setPixelSize(max(8, round(height * 0.075)))
            font.setBold(True)
            fm = QFontMetrics(font)
            tw, th = fm.horizontalAdvance(badge) + 8, fm.height() + 2
            r = QRectF(width - tw - 4, height - th - 4, tw, th)
            p.setPen(Qt.NoPen)
            p.setBrush(QColor(0, 0, 0, 205))
            p.drawRoundedRect(r, 3, 3)
            p.setFont(font)
            p.setPen(QColor("#ffffff"))
            p.drawText(r, Qt.AlignCenter, badge)
    return pil(buf)
