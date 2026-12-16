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
    alpha = image.getchannel("A")
    rgb = image.convert("RGB")
    if kind == "Sharpen":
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


def within(original, filtered, mask):
    """`filtered` only where `mask` (layer sized, L) is set: a selection."""
    if mask is None:
        return filtered
    return Image.composite(filtered, original, mask)

