"""A painting brush that works like Photoshop's round brush.

Round dabs are stamped along the mouse path every few pixels. Hardness sets
how much of the radius is solid before the edge fades out, and opacity caps
the whole stroke (going over the same spot in one stroke does not build up,
as in Photoshop). The stroke is kept as a float mask the size of the canvas;
the canvas shows it while painting and the editor applies it on release.
"""

import math
from functools import lru_cache

import numpy as np
from PIL import Image

SPACING = 0.1  # dab spacing, as a part of the brush diameter (Photoshop's 10 %)


@lru_cache(maxsize=16)
def dab(diameter, hardness):
    """A round dab: 1 inside the hard core, fading smoothly to 0 at the rim."""
    d = max(1, int(diameter))
    r = d / 2
    y, x = np.mgrid[0:d, 0:d].astype("f4")
    dist = np.hypot(x + 0.5 - r, y + 0.5 - r) / r
    core = min(max(hardness / 100, 0.0), 1.0)
    if core >= 1:
        # A hard brush still gets one pixel of anti-aliasing at its edge.
        a = np.clip((1 - dist) * r + 0.5, 0, 1)
    else:
        t = np.clip((dist - core) / (1 - core), 0, 1)
        a = 1 - t * t * (3 - 2 * t)
        a[dist >= 1] = 0
    return a.astype("f4")


class Stroke:
    def __init__(self, size, diameter, hardness=100, opacity=100):
        self.w, self.h = size
        self.mask = np.zeros((self.h, self.w), "f4")
        self.diameter = max(1, int(diameter))
        self.stamp = dab(self.diameter, hardness)
        self.opacity = min(max(opacity / 100, 0.0), 1.0)
        self.last = None
        self.left_over = 0.0
        self.box = None  # the painted area: left, top, right, bottom

    def _stamp(self, cx, cy):
        d = self.diameter
        x0 = round(cx - d / 2)
        y0 = round(cy - d / 2)
        x1, y1 = x0 + d, y0 + d
        sx0, sy0 = max(0, -x0), max(0, -y0)
        X0, Y0 = max(0, x0), max(0, y0)
        X1, Y1 = min(self.w, x1), min(self.h, y1)
        if X1 <= X0 or Y1 <= Y0:
            return
        part = self.stamp[sy0:sy0 + (Y1 - Y0), sx0:sx0 + (X1 - X0)]
        region = self.mask[Y0:Y1, X0:X1]
        # Dabs build up within the stroke ("over"), which keeps soft edges
        # smooth; the opacity then caps the whole stroke.
        region += part * (1 - region)
        box = (X0, Y0, X1, Y1)
        if self.box is None:
            self.box = box
        else:
            b = self.box
            self.box = (min(b[0], X0), min(b[1], Y0), max(b[2], X1), max(b[3], Y1))

    def to(self, x, y):
        """Paint from the last point to (x, y). Returns the painted area."""
        if self.last is None:
            self._stamp(x, y)
            self.last = (x, y)
            return self.box
        lx, ly = self.last
        dist = math.hypot(x - lx, y - ly)
        step = max(1.0, self.diameter * SPACING)
        pos = step - self.left_over
        while pos <= dist:
            t = pos / dist
            self._stamp(lx + (x - lx) * t, ly + (y - ly) * t)
            pos += step
        self.left_over = dist - (pos - step)
        self.last = (x, y)
        return self.box

    def image(self):
        """The stroke as an 8-bit mask with the opacity applied."""
        return Image.fromarray(np.round(self.mask * (255 * self.opacity)).astype("uint8"), "L")
