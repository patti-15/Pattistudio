"""Empatti Background Pack: drawn backgrounds for thumbnails (no assets).

Every background is computed here from gradients, soft light blobs, streaks
and particles, at any size, so it stays sharp at 1280 x 720 or 4K. Names
follow the Empatti brief (section 8).
"""

import numpy as np
from PIL import Image, ImageFilter

PACK = (
    "Dark Green", "Purple Magic", "Red Fire", "Blue Ice", "Golden Legendary",
    "Dark Arena", "Dual Color VS", "Radial Light", "Motion Blur Background",
    "Fantasy Particles",
)


def _rgb(hex_color):
    h = hex_color.lstrip("#")
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], "f")


def _grid(w, h):
    yy, xx = np.mgrid[:h, :w].astype("f")
    return xx / max(w - 1, 1), yy / max(h - 1, 1)


def _radial(w, h, cx, cy, radius):
    x, y = _grid(w, h)
    d = np.hypot((x - cx) * w / h, y - cy) / radius
    return np.clip(1 - d, 0, 1) ** 2


def _blobs(w, h, colors, count, seed, size=(0.15, 0.4)):
    rng = np.random.default_rng(seed)
    out = np.zeros((h, w, 3), "f")
    for _ in range(count):
        c = _rgb(colors[rng.integers(len(colors))])
        g = _radial(w, h, rng.uniform(0, 1), rng.uniform(0, 1), rng.uniform(*size))
        out += g[..., None] * c * rng.uniform(0.25, 0.6)
    return out


def _particles(w, h, color, count, seed, big=False):
    rng = np.random.default_rng(seed)
    layer = np.zeros((h, w), "f")
    k = h / 720
    for _ in range(count):
        x, y = int(rng.uniform(0, w)), int(rng.uniform(0, h))
        r = max(1, int(rng.uniform(1, 4 if not big else 7) * k))
        layer[max(0, y - r):y + r, max(0, x - r):x + r] = rng.uniform(0.4, 1.0)
    glow = np.asarray(Image.fromarray((layer * 255).astype("uint8")).filter(
        ImageFilter.GaussianBlur(3 * k)), "f") / 255
    return (np.maximum(layer, glow * 1.6))[..., None] * _rgb(color)


def _vignette(w, h, strength=0.7):
    x, y = _grid(w, h)
    d = np.hypot((x - 0.5) * 1.3, y - 0.5) / 0.75
    return 1 - np.clip(d, 0, 1) ** 2 * strength


def make(name, size=(1280, 720)):
    """The background `name` (from PACK) as an RGBA image of `size`."""
    w, h = size
    x, y = _grid(w, h)
    top_bottom = y[..., None]
    if name == "Dark Green":
        img = _rgb("#06140c") * (1 - top_bottom) + _rgb("#010604") * top_bottom
        img = img + _blobs(w, h, ["#14ff7a", "#0a8f4a"], 7, 1)
    elif name == "Purple Magic":
        img = _rgb("#14061f") * (1 - top_bottom) + _rgb("#05010a") * top_bottom
        img = img + _blobs(w, h, ["#9b30ff", "#ff2bd6", "#4b1fff"], 8, 2)
        img = img + _particles(w, h, "#e0b0ff", 70, 3)
    elif name == "Red Fire":
        img = _rgb("#0a0201") * (1 - top_bottom) + _rgb("#2a0600") * top_bottom
        img = img + _blobs(w, h, ["#ff3b00", "#ff9100"], 6, 4, (0.2, 0.5)) * (0.4 + y[..., None])
        img = img + _particles(w, h, "#ffb347", 90, 5)
    elif name == "Blue Ice":
        img = _rgb("#020a18") * (1 - top_bottom) + _rgb("#04203a") * top_bottom
        img = img + _blobs(w, h, ["#00e5ff", "#4d8bff", "#bff6ff"], 7, 6)
        img = img + _particles(w, h, "#dff8ff", 60, 7)
    elif name == "Golden Legendary":
        img = _rgb("#120c02") * (1 - top_bottom) + _rgb("#050300") * top_bottom
        img = img + _radial(w, h, 0.5, 0.45, 0.8)[..., None] * _rgb("#ffb000") * 0.55
        rays = (np.sin(np.arctan2(y - 0.45, (x - 0.5) * w / h) * 18) * 0.5 + 0.5) ** 6
        img = img + (rays * _radial(w, h, 0.5, 0.45, 1.1))[..., None] * _rgb("#ffd24a") * 0.18
        img = img + _particles(w, h, "#ffe28a", 60, 8)
    elif name == "Dark Arena":
        img = _rgb("#101216") * (1 - top_bottom) + _rgb("#030304") * top_bottom
        img = img + _radial(w, h, 0.5, 0.75, 0.6)[..., None] * _rgb("#5a6478") * 0.5
        img = img + _blobs(w, h, ["#2a3140"], 5, 9)
    elif name == "Dual Color VS":
        left = _rgb("#0050ff") * 0.55
        right = _rgb("#ff1838") * 0.55
        split = np.clip((x - 0.5 + (y - 0.5) * 0.25) * 12 + 0.5, 0, 1)[..., None]
        img = left * (1 - split) + right * split
        img = img * (0.35 + 0.65 * _radial(w, h, 0.5, 0.5, 1.2)[..., None])
        line = np.exp(-(((x - 0.5 + (y - 0.5) * 0.25) * w / 6) ** 2))[..., None]
        img = img + line * 255
    elif name == "Radial Light":
        img = np.zeros((h, w, 3), "f") + _rgb("#05060a")
        img = img + _radial(w, h, 0.5, 0.5, 0.9)[..., None] * _rgb("#c8d8ff") * 0.7
    elif name == "Motion Blur Background":
        rng = np.random.default_rng(10)
        rows = rng.uniform(0, 1, (h, 1)) ** 6
        streaks = np.asarray(Image.fromarray((np.repeat(rows, w, 1) * 255).astype("uint8"))
                             .filter(ImageFilter.GaussianBlur(2)), "f")[..., None] / 255
        img = _rgb("#060810") + streaks * _rgb("#8fb8ff") * 0.8
        img = img + _blobs(w, h, ["#1f6bff", "#00e5ff"], 4, 11, (0.3, 0.6)) * 0.6
    elif name == "Fantasy Particles":
        img = _rgb("#070512") * (1 - top_bottom) + _rgb("#0b1a1a") * top_bottom
        img = img + _blobs(w, h, ["#24ed93", "#7a3cff"], 6, 12)
        img = img + _particles(w, h, "#fff4c2", 140, 13, big=True)
    else:
        raise ValueError(f"Unknown background {name}")
    img = img * _vignette(w, h, 0.55 if name != "Radial Light" else 0.3)[..., None]
    out = Image.fromarray(np.clip(img, 0, 255).astype("uint8"), "RGB").convert("RGBA")
    return out
