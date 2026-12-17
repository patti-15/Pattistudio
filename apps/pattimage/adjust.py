"""Photoshop-style image adjustments (Image > Adjustments) and the retouch
brushes (Dodge, Burn, Sponge, Blur, Sharpen).

An adjustment has a few settings, each (label, low, high, default); the
editor shows them on sliders with a live preview and changes the layer's
pixels (only inside the selection when there is one). Transparency is kept.
"""

import cv2
import numpy as np
from PIL import Image, ImageOps

from . import filters

# name: [(setting, low, high, default), ...]
ADJUSTMENTS = {
    "Brightness/Contrast": [("Brightness", -150, 150, 0), ("Contrast", -50, 100, 0)],
    "Levels": [("Shadows (input black)", 0, 253, 0), ("Midtones (gamma x100)", 10, 999, 100),
               ("Highlights (input white)", 2, 255, 255)],
    "Hue/Saturation": [("Hue", -180, 180, 0), ("Saturation", -100, 100, 0), ("Lightness", -100, 100, 0)],
    "Vibrance": [("Vibrance", -100, 100, 40)],
    "Color Balance": [("Cyan - Red", -100, 100, 0), ("Magenta - Green", -100, 100, 0),
                      ("Yellow - Blue", -100, 100, 0)],
    "Exposure": [("Exposure (stops x100)", -500, 500, 0)],
    "Posterize": [("Levels", 2, 32, 4)],
    "Threshold": [("Level", 1, 255, 128)],
    "Photo Filter": [("Warm - Cool", -100, 100, -40), ("Density", 0, 100, 25)],
}
# no settings: applied at once
QUICK = ("Desaturate", "Auto Contrast", "Invert Colors")

RETOUCH = ("Dodge", "Burn", "Sponge", "Blur", "Sharpen")


def _split(image):
    image = image.convert("RGBA")
    a = np.asarray(image)
    return a[..., :3].astype("f4") / 255, a[..., 3]


def _join(rgb, alpha):
    out = np.dstack([np.round(np.clip(rgb, 0, 1) * 255).astype("uint8"), alpha])
    return Image.fromarray(out, "RGBA")


def _hls(rgb):
    return cv2.cvtColor(rgb, cv2.COLOR_RGB2HLS)  # H 0..360, L and S 0..1


def apply(image, kind, values=()):
    """`image` (RGBA) with the adjustment `kind`; `values` follow the
    settings in ADJUSTMENTS (defaults for missing ones)."""
    settings = ADJUSTMENTS.get(kind, [])
    values = list(values) + [s[3] for s in settings[len(values):]]
    rgb, alpha = _split(image)
    if kind == "Brightness/Contrast":
        brightness, contrast = values[0] / 255, values[1] / 100
        rgb = (rgb + brightness - 0.5) * (1 + contrast) + 0.5
    elif kind == "Levels":
        black, gamma, white = values[0] / 255, values[1] / 100, values[2] / 255
        white = max(white, black + 1 / 255)
        rgb = np.clip((rgb - black) / (white - black), 0, 1) ** (1 / gamma)
    elif kind == "Hue/Saturation":
        hls = _hls(np.ascontiguousarray(rgb))
        hls[..., 0] = (hls[..., 0] + values[0]) % 360
        sat = values[1] / 100
        s = hls[..., 2]
        hls[..., 2] = np.clip(s * (1 + sat), 0, 1)  # greys stay grey
        rgb = cv2.cvtColor(hls, cv2.COLOR_HLS2RGB)
        light = values[2] / 100
        rgb = rgb * (1 + light) if light < 0 else rgb + (1 - rgb) * light
    elif kind == "Vibrance":
        # raises the saturation of dull colours more than of strong ones
        grey = rgb.mean(axis=2, keepdims=True)
        sat = rgb.max(axis=2, keepdims=True) - rgb.min(axis=2, keepdims=True)
        amount = values[0] / 100 * (1 - sat) * 1.5
        rgb = grey + (rgb - grey) * (1 + amount)
    elif kind == "Color Balance":
        shift = np.array([values[0], values[1], values[2]], "f4") / 100 * 0.25
        # mostly in the midtones, as Photoshop's default
        weight = 4 * rgb.mean(axis=2, keepdims=True) * (1 - rgb.mean(axis=2, keepdims=True))
        rgb = rgb + shift * weight
    elif kind == "Exposure":
        rgb = rgb * 2 ** (values[0] / 100)
    elif kind == "Posterize":
        steps = max(2, int(values[0])) - 1
        rgb = np.round(rgb * steps) / steps
    elif kind == "Threshold":
        luma = rgb @ np.array([0.299, 0.587, 0.114], "f4")
        rgb = np.repeat((luma >= values[0] / 255).astype("f4")[..., None], 3, axis=2)
    elif kind == "Photo Filter":
        warm = np.array([1.0, 0.55, 0.1], "f4")
        cool = np.array([0.1, 0.45, 1.0], "f4")
        tone = warm if values[0] < 0 else cool
        density = values[1] / 100 * (abs(values[0]) / 100)
        luma = rgb.mean(axis=2, keepdims=True)
        tinted = rgb * (1 - density) + tone * luma * density * 2
        rgb = tinted * (luma.mean() + 1e-4) / (tinted.mean() + 1e-4)  # keep brightness
    elif kind == "Desaturate":
        luma = rgb @ np.array([0.299, 0.587, 0.114], "f4")
        rgb = np.repeat(luma[..., None], 3, axis=2)
    elif kind == "Auto Contrast":
        out = ImageOps.autocontrast(image.convert("RGB"), cutoff=0.5)
        out.putalpha(Image.fromarray(alpha))
        return out
    elif kind == "Invert Colors":
        rgb = 1 - rgb
    else:
        raise ValueError(kind)
    return _join(rgb, alpha)


def retouch(image, mode):
    """What a full-strength pass of a retouch brush does to `image`; the
    brush mixes it in where it was painted (and as hard as it was)."""
    image = image.convert("RGBA")
    if mode == "Blur":
        return filters.apply(image, "Gaussian Blur", 8)
    if mode == "Sharpen":
        return filters.apply(image, "Sharpen", 160)
    rgb, alpha = _split(image)
    if mode == "Dodge":  # lightens the midtones and highlights
        rgb = rgb + (1 - rgb) * 0.35 * (0.3 + rgb)
    elif mode == "Burn":  # darkens the midtones and shadows
        rgb = rgb * (1 - 0.35 * (1.3 - rgb))
    elif mode == "Sponge":  # takes colour out
        grey = rgb.mean(axis=2, keepdims=True)
        rgb = grey + (rgb - grey) * 0.4
    else:
        raise ValueError(mode)
    return _join(rgb, alpha)


def heal(image, mask):
    """Spot Healing and Content-Aware Fill: rebuild the pixels under `mask`
    (L, same size) from what surrounds them, keeping the soft edge of the
    mask so the repair blends in."""
    image = image.convert("RGBA")
    a = np.asarray(mask.convert("L"))
    hole = (a > 8).astype(np.uint8) * 255
    if not hole.any():
        return image
    # Inpainting cost grows with the area it looks at, so only the hole's
    # box (plus a margin to borrow texture from) is repaired.
    ys, xs = np.nonzero(hole)
    h, w = hole.shape
    pad = max(16, int(max(xs.max() - xs.min(), ys.max() - ys.min()) * 0.5))
    x0, y0 = max(0, xs.min() - pad), max(0, ys.min() - pad)
    x1, y1 = min(w, xs.max() + pad + 1), min(h, ys.max() + pad + 1)
    px = np.array(image)
    part = px[y0:y1, x0:x1]
    hole_part = cv2.dilate(hole[y0:y1, x0:x1], np.ones((3, 3), np.uint8))
    # Inpainting slows down with the hole's area, so a big hole is filled at
    # a smaller scale (about 40k pixels) and scaled back up into place.
    ph, pw = hole_part.shape
    scale = min(1.0, (40000 / max(1, np.count_nonzero(hole_part))) ** 0.5)
    work, work_hole = part, hole_part
    if scale < 1:
        size = (max(8, round(pw * scale)), max(8, round(ph * scale)))
        work = cv2.resize(part, size, interpolation=cv2.INTER_AREA)
        work_hole = (cv2.resize(hole_part, size, interpolation=cv2.INTER_AREA) > 0).astype(np.uint8) * 255
    radius = 3 if work_hole.mean() < 40 else 6
    fixed = np.empty_like(work)
    fixed[..., :3] = cv2.inpaint(np.ascontiguousarray(work[..., :3]), work_hole, radius, cv2.INPAINT_TELEA)
    fixed[..., 3] = cv2.inpaint(np.ascontiguousarray(work[..., 3]), work_hole, radius, cv2.INPAINT_TELEA)
    if scale < 1:
        fixed = cv2.resize(fixed, (pw, ph), interpolation=cv2.INTER_CUBIC)
    px[y0:y1, x0:x1] = np.where(hole_part[..., None] > 0, fixed, part)
    return Image.composite(Image.fromarray(px), image, mask.convert("L"))
