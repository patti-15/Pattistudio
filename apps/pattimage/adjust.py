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
    # Output level of the curve at 0, 25, 50, 75 and 100 % input; the curve
    # passes smoothly through them (an S-curve: lower 25 %, raise 75 %).
    "Curves": [("Black (0 %)", 0, 255, 0), ("Shadows (25 %)", 0, 255, 64),
               ("Midtones (50 %)", 0, 255, 128), ("Highlights (75 %)", 0, 255, 191),
               ("White (100 %)", 0, 255, 255)],
    "Shadows/Highlights": [("Shadows", 0, 100, 35), ("Highlights", 0, 100, 0),
                           ("Radius", 1, 100, 30)],
    "Channel Mixer": [("Red from red %", -200, 200, 100), ("Green from green %", -200, 200, 100),
                      ("Blue from blue %", -200, 200, 100), ("Monochrome (0/1)", 0, 1, 0)],
    "Gradient Map": [("Shadow hue", 0, 360, 240), ("Highlight hue", 0, 360, 40),
                     ("Saturation", 0, 100, 70), ("Mix %", 0, 100, 100)],
}
# no settings: applied at once
QUICK = ("Desaturate", "Auto Contrast", "Auto Tone", "Auto Color", "Invert Colors")

RETOUCH = ("Dodge", "Burn", "Sponge", "Blur", "Sharpen")


def _split(image):
    image = image.convert("RGBA")
    a = np.asarray(image)
    return a[..., :3].astype("f4") / 255, a[..., 3]


def _join(rgb, alpha):
    out = np.dstack([np.round(np.clip(rgb, 0, 1) * 255).astype("uint8"), alpha])
    return Image.fromarray(out, "RGBA")


def curve_table(points):
    """256-entry curve through output levels at 0, 25, 50, 75 and 100 %
    input (monotone cubic, so it never overshoots between the points)."""
    x = np.array([0, 0.25, 0.5, 0.75, 1.0])
    y = np.asarray(points, "f8") / 255
    d = np.diff(y) / 0.25
    m = np.zeros(5)
    m[0], m[-1] = d[0], d[-1]
    for i in range(1, 4):
        m[i] = 0 if d[i - 1] * d[i] <= 0 else 2 / (1 / d[i - 1] + 1 / d[i])
    t = np.linspace(0, 1, 256)
    k = np.minimum((t / 0.25).astype(int), 3)
    h = 0.25
    s = (t - x[k]) / h
    h00, h10 = 2 * s**3 - 3 * s**2 + 1, s**3 - 2 * s**2 + s
    h01, h11 = -2 * s**3 + 3 * s**2, s**3 - s**2
    out = h00 * y[k] + h10 * h * m[k] + h01 * y[k + 1] + h11 * h * m[k + 1]
    return np.clip(out, 0, 1).astype("f4")


def _hue_rgb(hue, saturation):
    hls = np.array([[[hue % 360, 0.5, saturation]]], "f4")
    return cv2.cvtColor(hls, cv2.COLOR_HLS2RGB)[0, 0]


def _percentile(hist, q):
    """Level (0..255) below which q (0..1) of the pixels of `hist` lie."""
    c = np.cumsum(hist)
    return int(np.searchsorted(c, q * c[-1]))


def _lookup(image, kind, values):
    """Adjustments that are a table per channel, applied on 8-bit pixels
    (several times faster than the float path at 1080p)."""
    if kind not in ("Curves", "Gradient Map", "Auto Tone", "Auto Color"):
        return None
    image = image.convert("RGBA")
    r, g, b, a = image.split()
    ramp = np.arange(256, dtype="f4") / 255
    if kind == "Curves":
        table = np.round(curve_table(values) * 255).astype(np.uint8).tolist()
        return Image.merge("RGBA", [c.point(table) for c in (r, g, b)] + [a])
    if kind == "Gradient Map":
        luma = image.convert("RGB").convert("L")
        sat = values[2] / 100
        dark = _hue_rgb(values[0], sat) * 0.35
        light = 1 - (1 - _hue_rgb(values[1], sat)) * 0.35
        t = ramp[:, None]
        mapped = np.where(t < 0.5, dark * (t * 2), dark + (light - dark) * (t - 0.5) * 2)
        mapped = np.where(t < 0.5, mapped, mapped + (1 - mapped) * ((t - 0.5) * 2) ** 3)
        tables = np.round(np.clip(mapped, 0, 1) * 255).astype(np.uint8)
        out = Image.merge("RGB", [luma.point(tables[:, i].tolist()) for i in range(3)])
        mix = values[3] / 100
        if mix < 1:
            out = Image.blend(image.convert("RGB"), out, mix)
        out.putalpha(a)
        return out
    channels = (r, g, b)
    hists = [np.array(c.histogram(), "f8") for c in channels]
    if kind == "Auto Tone":
        # Per channel: the darkest 0.5 % to black, the brightest to white.
        bounds = [(_percentile(h, 0.005), _percentile(h, 0.995)) for h in hists]
    else:
        # Auto Color: the mid-tones are balanced so their average is grey,
        # then the contrast is stretched as one (keeps the overall look).
        luma = np.asarray(image.convert("RGB").convert("L"))
        mid = (luma > 51) & (luma < 204)
        px = np.asarray(image)[..., :3]
        avg = (px[mid] if mid.any() else px.reshape(-1, 3)).mean(axis=0) / 255
        gains = avg.mean() / np.maximum(avg, 1e-3)
        scaled = [np.clip(ramp * gain, 0, 4) for gain in gains]
        total = np.zeros(1024)
        for h, sc in zip(hists, scaled):
            np.add.at(total, np.minimum((sc * 255).astype(int), 1023), h)
        lo, hi = _percentile(total, 0.005) / 255, _percentile(total, 0.995) / 255
        hi = max(hi, lo + 1 / 255)
        tables = [np.round(np.clip((sc - lo) / (hi - lo), 0, 1) * 255).astype(np.uint8).tolist()
                  for sc in scaled]
        return Image.merge("RGBA", [c.point(t) for c, t in zip(channels, tables)] + [a])
    tables = []
    for lo, hi in bounds:
        hi = max(hi, lo + 1)
        tables.append(np.round(np.clip((np.arange(256) - lo) / (hi - lo), 0, 1) * 255)
                      .astype(np.uint8).tolist())
    return Image.merge("RGBA", [c.point(t) for c, t in zip(channels, tables)] + [a])


def _hls(rgb):
    return cv2.cvtColor(rgb, cv2.COLOR_RGB2HLS)  # H 0..360, L and S 0..1


def apply(image, kind, values=()):
    """`image` (RGBA) with the adjustment `kind`; `values` follow the
    settings in ADJUSTMENTS (defaults for missing ones)."""
    settings = ADJUSTMENTS.get(kind, [])
    values = list(values) + [s[3] for s in settings[len(values):]]
    fast = _lookup(image, kind, values)
    if fast is not None:
        return fast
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
    elif kind == "Shadows/Highlights":
        # A blurred brightness map decides where to lift (dark areas) and
        # where to pull down (bright areas), so local contrast stays.
        luma = rgb @ np.array([0.299, 0.587, 0.114], "f4")
        sigma = max(1.0, values[2] / 100 * max(luma.shape) / 20)
        # The map is smooth, so it is blurred at a quarter of the size.
        f = 4 if min(luma.shape) >= 64 else 1
        small = cv2.resize(luma, (luma.shape[1] // f, luma.shape[0] // f), interpolation=cv2.INTER_AREA)
        base = cv2.resize(cv2.GaussianBlur(small, (0, 0), max(0.5, sigma / f)),
                          (luma.shape[1], luma.shape[0]), interpolation=cv2.INTER_LINEAR)
        lift = values[0] / 100 * 0.6 * (1 - base) ** 2
        pull = values[1] / 100 * 0.5 * base**2
        rgb = rgb + (1 - rgb) * lift[..., None] - rgb * pull[..., None]
    elif kind == "Channel Mixer":
        gains = np.array(values[:3], "f4") / 100
        if values[3] >= 1:
            luma = (rgb * gains * np.array([0.299, 0.587, 0.114], "f4")).sum(axis=2)
            luma = luma / max(1e-4, float((gains * np.array([0.299, 0.587, 0.114])).sum()))
            rgb = np.repeat(luma[..., None], 3, axis=2)
        else:
            rgb = rgb * gains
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
