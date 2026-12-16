"""Data-driven thumbnail generators (Empatti brief): Buff & Nerf, bracket.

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


# Tournament bracket (Empatti brief: BO3 / BO5 scoreboard) ------------------


@dataclass
class Match:
    a: str
    b: str
    score_a: int | None = None
    score_b: int | None = None
    best_of: int = 3

    @property
    def winner(self):
        """The player who reached the winning score, else None."""
        need = self.best_of // 2 + 1
        if self.score_a is not None and self.score_a >= need:
            return self.a
        if self.score_b is not None and self.score_b >= need:
            return self.b
        return None


def parse_score(text, best_of=3):
    """'2-1' -> (2, 1); '' -> (None, None). Rejects impossible scores."""
    text = text.strip().replace(":", "-")
    if not text:
        return None, None
    a, sep, b = text.partition("-")
    if not sep or not a.strip().isdigit() or not b.strip().isdigit():
        raise ValueError(f"Write scores like 2-1 (not “{text}”).")
    a, b = int(a), int(b)
    need = best_of // 2 + 1
    if a > need or b > need or (a == need and b == need) or a + b > best_of:
        raise ValueError(f"{a}-{b} is not a possible best-of-{best_of} score.")
    return a, b


def bracket_rounds(players, scores=(), best_of=3):
    """Single-elimination rounds for 2, 4 or 8 players. `scores` are '2-1'
    strings in play order (first round top to bottom, then the next round).
    A match without a winner sends "TBD" on."""
    players = [p.strip() or "TBD" for p in players]
    size = 2
    while size < len(players):
        size *= 2
    if not 2 <= len(players) <= 8:
        raise ValueError("A bracket needs 2 to 8 players.")
    players += ["BYE"] * (size - len(players))
    scores = list(scores)
    rounds, current, k = [], players, 0
    while len(current) > 1:
        matches = []
        for i in range(0, len(current), 2):
            sa, sb = parse_score(scores[k] if k < len(scores) else "", best_of)
            k += 1
            m = Match(current[i], current[i + 1], sa, sb, best_of)
            if m.winner is None and "BYE" in (m.a, m.b) and m.a != m.b:
                m = Match(m.a, m.b, *((1, 0) if m.b == "BYE" else (0, 1)), best_of=1)
            matches.append(m)
        rounds.append(matches)
        current = [m.winner or "TBD" for m in matches]
    return rounds


def _panel(w, h, color, radius=10):
    s = 4
    im = Image.new("RGBA", (w * s, h * s))
    ImageDraw.Draw(im).rounded_rectangle((0, 0, w * s - 1, h * s - 1), radius * s, fill=color)
    return im.resize((w, h), Image.Resampling.LANCZOS)


def bracket(players, scores=(), best_of=3, size=(1280, 720), title="TOURNAMENT"):
    """Editable layers of a single-elimination bracket: one panel, name and
    score per player slot, the lines between rounds, a gold champion box."""
    W, H = size
    k = H / 720
    rounds = bracket_rounds(players, scores, best_of)
    layers = [Layer("Background (drop a blurred frame)", Image.new("RGBA", size, (8, 10, 22, 255)))]
    fx = {"Stroke": dict(STYLES["Stroke"], color="#000000", size=3),
          "Drop Shadow": dict(STYLES["Drop Shadow"], distance=4, size=6)}

    def text(name, value, x, y, px, color="#ffffff", fit=0, font="Arial"):
        return Layer(name, text=value, font=font, size=max(8, round(px * k)), color=color,
                     x=round(x), y=round(y), effects=dict(fx), ordered=True, fit_width=fit)

    head = text("Title", title, 0, 14 * k, 64, font="Impact")
    layers.append(Layer(**{**vars(head), "x": (W - head.render(False)[0].width) // 2}))
    sub = text("Format", f"BEST OF {best_of}", 0, 92 * k, 26, color="#ffd400")
    layers.append(Layer(**{**vars(sub), "x": (W - sub.render(False)[0].width) // 2}))
    columns = len(rounds) + 1
    col_w = (W - 80 * k) / columns
    box_w, box_h = round(col_w * 0.78), round(44 * k)
    top, bottom = 150 * k, H - 30 * k
    lines = Image.new("RGBA", size)
    draw = ImageDraw.Draw(lines)
    centers = []
    for r, matches in enumerate(rounds):
        x = 40 * k + r * col_w
        slots = len(matches) * 2
        gap = (bottom - top) / slots
        row = []
        for i, m in enumerate(matches):
            for j, (name, score) in enumerate(((m.a, m.score_a), (m.b, m.score_b))):
                cy = top + gap * (i * 2 + j + 0.5)
                won = m.winner == name and name not in ("TBD", "BYE")
                lost = m.winner is not None and not won
                color = (40, 120, 60, 235) if won else (34, 40, 66, 235)
                y = round(cy - box_h / 2)
                layers.append(Layer(f"R{r + 1} M{i + 1} slot {j + 1}", _panel(box_w, box_h, color),
                                    x=round(x), y=y,
                                    effects={"Stroke": dict(STYLES["Stroke"], size=2,
                                                            color=GOOD if won else "#5a6a9a")},
                                    ordered=True))
                layers.append(text(f"R{r + 1} M{i + 1} name {j + 1}", name, x + 12 * k,
                                   y + 9 * k, 24, color="#8a90a6" if lost else "#ffffff",
                                   fit=round(box_w - 70 * k)))
                if score is not None and m.best_of > 1:
                    layers.append(text(f"R{r + 1} M{i + 1} score {j + 1}", str(score),
                                       x + box_w - 34 * k, y + 8 * k, 26,
                                       color="#ffd400" if won else "#cfd6e4"))
            mid = top + gap * (i * 2 + 1)
            row.append(mid)
            # Lines: both slots to the next round's slot.
            x1, x2 = x + box_w, x + col_w
            for j in (0, 1):
                cy = top + gap * (i * 2 + j + 0.5)
                draw.line((x1, cy, (x1 + x2) / 2, cy), fill=(120, 140, 200, 255), width=max(2, round(2 * k)))
            draw.line(((x1 + x2) / 2, top + gap * (i * 2 + 0.5), (x1 + x2) / 2,
                       top + gap * (i * 2 + 1.5)), fill=(120, 140, 200, 255), width=max(2, round(2 * k)))
            draw.line(((x1 + x2) / 2, mid, x2, mid), fill=(120, 140, 200, 255), width=max(2, round(2 * k)))
        centers.append(row)
    layers.insert(1, Layer("Bracket lines", lines))
    champion = rounds[-1][0].winner or "TBD"
    x = 40 * k + len(rounds) * col_w
    cy = (top + bottom) / 2
    y = round(cy - box_h * 0.75)
    layers.append(Layer("Champion box", _panel(box_w, round(box_h * 1.5), (60, 46, 8, 240)),
                        x=round(x), y=y,
                        effects={"Outer Glow": glow_preset("Legendary Gold", H),
                                 "Stroke": dict(STYLES["Stroke"], size=3, color="#ffd400")},
                        ordered=True))
    layers.append(text("Champion", champion, x + 12 * k, y + 14 * k, 30, color="#ffd400",
                       fit=round(box_w - 24 * k)))
    layers.append(text("Champion label", "CHAMPION", x, y - 34 * k, 22, color="#ffd400"))
    return layers


def fill_texts(layers, values, width):
    """Text layers whose text is a key of `values` get the new text (and name).
    Titles centered on the canvas stay centered."""
    out = []
    for layer in layers:
        new = values.get(layer.text) if layer.image is None else None
        if new is None or new == layer.text:
            out.append(layer)
            continue
        w = layer.render(False)[0].width
        centered = abs(layer.x + w / 2 - width / 2) <= 4
        changed = Layer(**{**vars(layer), "text": new, "name": new.split("\n")[0][:48] or layer.name})
        if centered:
            changed = Layer(**{**vars(changed), "x": (width - changed.render(False)[0].width) // 2})
        out.append(changed)
    return out


VERSUS_FIELDS = (
    ("Player 1", "PLAYER 1"),
    ("Player 1 class · books", "BLADE DANCER · 7 BOOKS"),
    ("Player 2", "PLAYER 2"),
    ("Player 2 class · books", "BEASTMASTER · 4 BOOKS"),
    ("Episode", "EPISODE 1"),
)


FORMATS = {
    "YouTube Shorts / TikTok (1080 x 1920)": (1080, 1920),
    "Square post (1080 x 1080)": (1080, 1080),
    "YouTube thumbnail (1280 x 720)": (1280, 720),
}
_SCALED_EFFECT_KEYS = ("size", "distance", "spread", "choke")


def reframe(layers, size, new_size, background=None):
    """The same design in another shape (a thumbnail as a Shorts cover):
    every layer is scaled to fit and centred, and the empty bands get a
    blurred, darkened copy of the whole picture (`background`, the old
    canvas rendered). Every layer stays editable."""
    from dataclasses import replace

    from PIL import ImageEnhance, ImageFilter

    w, h = size
    nw, nh = new_size
    k = min(nw / w, nh / h)
    ox, oy = round((nw - w * k) / 2), round((nh - h * k) / 2)
    out = []
    if background is not None and (ox > 2 or oy > 2):
        cover = max(nw / w, nh / h)
        bg = background.convert("RGBA").resize((max(1, round(w * cover)), max(1, round(h * cover))),
                                               Image.Resampling.LANCZOS)
        left, top = (bg.width - nw) // 2, (bg.height - nh) // 2
        bg = bg.crop((left, top, left + nw, top + nh)).filter(ImageFilter.GaussianBlur(max(nw, nh) / 40))
        bg = ImageEnhance.Brightness(bg).enhance(0.55)
        out.append(Layer("Background (blurred copy)", bg))

    def scaled(v):
        return max(1, round(v * k)) if v > 0 else v

    for layer in layers:
        changes = {"x": ox + round(layer.x * k), "y": oy + round(layer.y * k)}
        if layer.image is not None:
            changes["width"] = scaled(layer.width or layer.image.width)
            changes["height"] = scaled(layer.height or layer.image.height)
        else:
            changes["size"] = min(1000, scaled(layer.size))
            changes["fit_width"] = scaled(layer.fit_width)
            changes["spacing"] = min(200, round(layer.spacing * k))
            changes["leading"] = round(layer.leading * k)
            changes["width"], changes["height"] = scaled(layer.width), scaled(layer.height)
        changes["effects"] = {
            key: {n: (scaled(v) if n in _SCALED_EFFECT_KEYS and isinstance(v, int) else v)
                  for n, v in fx.items()}
            for key, fx in layer.effects.items()
        }
        out.append(replace(layer, **changes))
    return tuple(out)
