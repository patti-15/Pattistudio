"""Data-driven thumbnail generators (Empatti brief): Buff & Nerf.

`buff_nerf()` turns rows of (skill, old value, new value, unit, lower is
better, icon) into ordinary, editable Pattimage layers: icon, neon frame,
arrows, value text. Nothing is baked into one picture.
"""

from dataclasses import dataclass

from PIL import Image, ImageDraw

from .engine import STYLES, Layer, glow_preset, read_image

GOOD, BAD, SAME = "#00ff66", "#ff1838", "#cfd6e4"


@dataclass
class Change:
    direction: str  # "up", "down" or "same" (the value)
    good: bool | None  # better for the player? None when unchanged
    percent: float | None  # None when the old value is 0 (no valid percentage)


def change(old, new, lower_is_better=False):
    direction = "up" if new > old else "down" if new < old else "same"
    if direction == "same":
        good = None
    else:
        good = (direction == "down") if lower_is_better else (direction == "up")
    percent = None if old == 0 else (new - old) / abs(old) * 100
    return Change(direction, good, percent)


def describe(c):
    if c.direction == "same":
        return "±0%"
    if c.percent is None:
        return "NEW" if c.direction != "same" else "±0"
    return f"{c.percent:+.1f}%".replace(".0%", "%")


def _number(v):
    return f"{v:g}"


def _arrows(direction, color, size=56):
    s = size * 4
    im = Image.new("RGBA", (s, s))
    d = ImageDraw.Draw(im)
    if direction == "same":
        d.ellipse((s * 0.2, s * 0.2, s * 0.8, s * 0.8), outline=color, width=s // 10)
    else:
        for k in (0, 1):
            top = s * (0.08 + 0.42 * k)
            pts = [(s * 0.5, top), (s * 0.92, top + s * 0.4), (s * 0.08, top + s * 0.4)]
            if direction == "down":
                pts = [(x, s - y) for x, y in pts]
            d.polygon(pts, fill=color)
    return im.resize((size, size), Image.Resampling.LANCZOS)


def _icon(path, size):
    if path:
        image = read_image(path)
        k = min(size / image.width, size / image.height)
        return image, round(image.width * k), round(image.height * k)
    im = Image.new("RGBA", (size, size), (70, 74, 84, 235))
    return im, size, size


@dataclass
class Row:
    skill: str
    old: float
    new: float
    unit: str = ""
    lower_is_better: bool = False
    icon: str = ""


def buff_nerf(rows, size=(1280, 720), title="BUFF & NERF", subtitle="UPDATE"):
    W, H = size
    k = H / 720
    layers = []
    bg = Image.new("RGBA", size, (8, 12, 20, 255))
    layers.append(Layer("Background (drop a blurred frame)", bg))
    text_fx = {"Stroke": dict(STYLES["Stroke"], color="#000000", size=4),
               "Drop Shadow": dict(STYLES["Drop Shadow"], distance=5, size=8)}

    def text(name, value, x, y, px, color="#ffffff", font="Arial", fit=0):
        return Layer(name, text=value, font=font, size=max(8, round(px * k)), color=color,
                     x=round(x), y=round(y), effects=dict(text_fx), ordered=True,
                     fit_width=fit)

    head = text("Title", title, 0, 16 * k, 84, font="Impact")
    head = Layer(**{**vars(head), "x": (W - head.render(False)[0].width) // 2,
                    "word_colors": {"BUFF": GOOD, "NERF": BAD}})
    layers.append(head)
    if subtitle:
        sub = text("Subtitle", subtitle, 0, 112 * k, 36, color="#ffe600")
        layers.append(Layer(**{**vars(sub), "x": (W - sub.render(False)[0].width) // 2}))
    rows = list(rows)[:8]
    top, gap = 180 * k, (H - 200 * k) / max(len(rows), 1)
    icon_px = round(min(96 * k, gap * 0.8))
    for i, row in enumerate(rows):
        c = change(row.old, row.new, row.lower_is_better)
        color = SAME if c.good is None else GOOD if c.good else BAD
        y = top + i * gap
        image, w, h = _icon(row.icon, icon_px)
        glow = glow_preset("Buff Green" if c.good else "Nerf Red", H) if c.good is not None else None
        fx = {"Stroke": dict(STYLES["Stroke"], color=color, size=max(2, round(3 * k)))}
        if glow:
            fx = {"Outer Glow": glow, **fx}
        layers.append(Layer(f"{row.skill} icon", image, x=round(80 * k), y=round(y),
                            width=w, height=h, effects=fx, ordered=True))
        x = 80 * k + icon_px + 30 * k
        layers.append(text(f"{row.skill} name", row.skill.upper(), x, y - 4 * k, 34,
                           fit=round(W * 0.38)))
        values = f"{_number(row.old)}{row.unit}  →  {_number(row.new)}{row.unit}"
        layers.append(text(f"{row.skill} values", values, x, y + 40 * k, 30, color="#cfd6e4"))
        layers.append(text(f"{row.skill} change", describe(c), W * 0.66, y + 10 * k, 46,
                           color=color, font="Impact"))
        arrows = _arrows(c.direction, color, round(56 * k))
        afx = {"Outer Glow": glow} if glow else {}
        layers.append(Layer(f"{row.skill} arrows", arrows, x=round(W * 0.85), y=round(y + 10 * k),
                            effects=afx, ordered=True))
    return layers
