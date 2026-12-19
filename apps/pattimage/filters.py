"""Image filters with an amount, as in Photoshop's Filter menu.

Each filter has one setting (its strength) with a range and a default; the
editor shows it on a slider with a live preview. Filters work on the colour
of an RGBA layer and keep its transparency (blurs also soften the edge of a
cut-out, like Photoshop's Gaussian Blur on a layer)."""

import cv2
import numpy as np
from PIL import Image, ImageFilter, ImageOps

# name: (setting, unit, low, high, default)
FILTERS = {
    "Gaussian Blur": ("Radius", " px", 0, 250, 5),
    "Motion Blur": ("Distance", " px", 1, 500, 30),
    "Sharpen": ("Amount", " %", 0, 500, 100),
    "Grayscale": ("Amount", " %", 0, 100, 100),
    "Invert": ("Amount", " %", 0, 100, 100),
    "Pixelate": ("Cell size", " px", 2, 200, 8),
    "Noise": ("Amount", " %", 0, 100, 15),
    "Radial Blur": ("Zoom", " %", 0, 100, 12),
    "Surface Blur": ("Smoothing", " %", 0, 100, 40),
    "Dust & Scratches": ("Radius", " px", 1, 20, 2),
    "High Pass": ("Radius", " px", 1, 100, 10),
    "Find Edges": ("Amount", " %", 0, 100, 100),
    "Emboss": ("Height", " px", 1, 10, 2),
    "Vignette": ("Amount", " %", 0, 100, 45),
    "Bloom": ("Amount", " %", 0, 200, 60),
}


def _premultiplied_blur(image, blur):
    """Blurs colour and alpha together without dark fringes at clear edges."""
    a = np.asarray(image, "f4") / 255
    rgb = a[..., :3] * a[..., 3:]
    out = blur(np.dstack([rgb, a[..., 3:]]))
    alpha = out[..., 3:]
    rgb = np.where(alpha > 1e-4, out[..., :3] / np.maximum(alpha, 1e-4), 0)
    return Image.fromarray(np.round(np.dstack([rgb, alpha]).clip(0, 1) * 255).astype("uint8"), "RGBA")


def apply(image, kind, amount, angle=0):
    """`image` with the filter `kind` at `amount` (in the filter's unit)."""
    image = image.convert("RGBA")
    if kind == "Gaussian Blur":
        if amount <= 0:
            return image
        sigma = amount / 2  # Photoshop's radius is about two sigma
        return _premultiplied_blur(
            image, lambda a: cv2.GaussianBlur(a, (0, 0), sigma, borderType=cv2.BORDER_REPLICATE))
    if kind == "Motion Blur":
        length = max(1, int(amount))
        kernel = np.zeros((length, length), "f4")
        kernel[length // 2, :] = 1
        if angle:
            rot = cv2.getRotationMatrix2D(((length - 1) / 2, (length - 1) / 2), angle, 1)
            kernel = cv2.warpAffine(kernel, rot, (length, length))
        kernel /= max(kernel.sum(), 1e-6)
        return _premultiplied_blur(
            image, lambda a: cv2.filter2D(a, -1, kernel, borderType=cv2.BORDER_REPLICATE))
    if kind == "Radial Blur":
        return _zoom_blur(image, amount)
    alpha = image.getchannel("A")
    rgb = image.convert("RGB")
    px = np.asarray(rgb)
    if kind == "Surface Blur":
        # Edge-preserving smoothing (skin, gradients) on a smaller copy for
        # big layers; the detail it keeps is mixed back in full size.
        strength = amount / 100
        sigma_color = 10 + 70 * strength
        small, f = px, 1
        while max(small.shape[:2]) > 1400:
            f *= 2
            small = cv2.resize(px, (px.shape[1] // f, px.shape[0] // f), interpolation=cv2.INTER_AREA)
        smooth = cv2.bilateralFilter(small, 9, sigma_color, 3 + 6 * strength)
        if f > 1:
            delta = smooth.astype("f4") - small.astype("f4")
            delta = cv2.resize(delta, (px.shape[1], px.shape[0]), interpolation=cv2.INTER_LINEAR)
            smooth = np.clip(px.astype("f4") + delta, 0, 255).astype("uint8")
        out = Image.fromarray(smooth, "RGB")
    elif kind == "Dust & Scratches":
        k = int(amount) * 2 + 1
        out = Image.fromarray(cv2.medianBlur(px, min(k, 41)), "RGB")
    elif kind == "High Pass":
        blur = cv2.GaussianBlur(px.astype("f4"), (0, 0), max(0.5, amount / 2))
        out = Image.fromarray(np.clip(px.astype("f4") - blur + 128, 0, 255).astype("uint8"), "RGB")
    elif kind == "Find Edges":
        grey = cv2.cvtColor(px, cv2.COLOR_RGB2GRAY).astype("f4")
        gx, gy = cv2.Sobel(grey, cv2.CV_32F, 1, 0), cv2.Sobel(grey, cv2.CV_32F, 0, 1)
        edges = 255 - np.clip(np.hypot(gx, gy) / 2, 0, 255)
        edges = Image.fromarray(edges.astype("uint8")).convert("RGB")
        out = Image.blend(rgb, edges, amount / 100)
    elif kind == "Emboss":
        grey = cv2.cvtColor(px, cv2.COLOR_RGB2GRAY).astype("f4")
        d = max(1, int(amount))
        shifted = np.roll(np.roll(grey, d, axis=0), d, axis=1)
        relief = np.clip(128 + (grey - shifted) * 2, 0, 255).astype("uint8")
        out = Image.fromarray(relief).convert("RGB")
    elif kind == "Vignette":
        h, w = px.shape[:2]
        yy, xx = np.ogrid[:h, :w]
        r = np.hypot((xx - w / 2) / (w / 2), (yy - h / 2) / (h / 2)) / np.sqrt(2)
        shade = 1 - amount / 100 * np.clip((r - 0.35) / 0.65, 0, 1) ** 1.6
        out = Image.fromarray((px * shade[..., None].astype("f4")).astype("uint8"), "RGB")
    elif kind == "Bloom":
        # Bright parts glow: a blurred copy of the highlights added on top.
        f = 4 if min(px.shape[:2]) >= 64 else 1
        small = cv2.resize(px, (px.shape[1] // f, px.shape[0] // f), interpolation=cv2.INTER_AREA).astype("f4")
        bright = np.clip(small - 170, 0, None) * (255 / 85)
        glow = cv2.GaussianBlur(bright, (0, 0), max(2.0, min(px.shape[:2]) / 25 / f))
        glow = cv2.resize(glow, (px.shape[1], px.shape[0]), interpolation=cv2.INTER_LINEAR)
        base = px.astype("f4")
        out = Image.fromarray(np.clip(255 - (255 - base) * (255 - glow * amount / 100 * 0.6) / 255, 0, 255)
                              .astype("uint8"), "RGB")
    elif kind == "Sharpen":
        out = rgb.filter(ImageFilter.UnsharpMask(radius=2, percent=int(amount), threshold=0))
    elif kind == "Grayscale":
        out = Image.blend(rgb, ImageOps.grayscale(rgb).convert("RGB"), amount / 100)
    elif kind == "Invert":
        out = Image.blend(rgb, ImageOps.invert(rgb), amount / 100)
    elif kind == "Pixelate":
        cell = max(1, int(amount))
        small = rgb.resize((max(1, rgb.width // cell), max(1, rgb.height // cell)), Image.Resampling.BOX)
        out = small.resize(rgb.size, Image.Resampling.NEAREST)
    elif kind == "Noise":
        noise = np.random.default_rng(7).normal(0, 255 * amount / 100 / 2, (rgb.height, rgb.width, 1))
        out = Image.fromarray(np.clip(np.asarray(rgb, "f4") + noise, 0, 255).astype("uint8"), "RGB")
    else:
        raise ValueError(kind)
    out.putalpha(alpha)
    return out


def _zoom_blur(image, amount, steps=12):
    """Radial (zoom) blur about the centre, premultiplied so cut-out edges
    stay clean; big layers are blurred at half size, which looks the same."""
    if amount < 1:
        return image
    data = np.asarray(image, "f4")
    h, w = data.shape[:2]
    f = 2 if max(w, h) > 1280 else 1
    if f > 1:
        data = cv2.resize(data, (w // f, h // f), interpolation=cv2.INTER_AREA)
    a = data[..., 3:4] / 255
    pre = np.dstack([data[..., :3] * a, data[..., 3:4]])
    acc = np.zeros_like(pre)
    sh, sw = pre.shape[:2]
    cx, cy = sw / 2, sh / 2
    for i in range(steps):
        s = 1 + amount / 100 * i / (steps - 1)
        m = np.float32([[s, 0, cx * (1 - s)], [0, s, cy * (1 - s)]])
        acc += cv2.warpAffine(pre, m, (sw, sh), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
    acc /= steps
    if f > 1:
        acc = cv2.resize(acc, (w, h), interpolation=cv2.INTER_LINEAR)
    alpha = acc[..., 3:4] / 255
    out = np.dstack([acc[..., :3] / np.maximum(alpha, 1e-6), acc[..., 3:4]])
    return Image.fromarray(np.clip(out, 0, 255).astype("uint8"), "RGBA")


def within(original, filtered, mask):
    """`filtered` only where `mask` (layer sized, L) is set: a selection."""
    if mask is None:
        return filtered
    return Image.composite(filtered, original, mask)

