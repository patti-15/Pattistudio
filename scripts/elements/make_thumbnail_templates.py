"""Build the Empatti thumbnail templates for Pattimage (1280 x 720).

Run from the repository root with the Pattimage environment:
    python scripts/elements/make_thumbnail_templates.py
Writes apps/templates/*.pattimage. Every part is a separate, editable layer:
text stays text, effects stay layer styles, and the gray "drop your ..."
boxes are placeholders for Layer > Replace image (which keeps the box, its
glow and its mask). All art here is drawn by this script: no game assets.
"""

import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "apps"))

import numpy as np
from pattimage.backgrounds import make as pack_background
from pattimage.engine import STYLES, Document, Layer, glow_preset, new_effect
from PIL import Image, ImageDraw, ImageFilter
from PySide6.QtGui import QGuiApplication

W, H = 1280, 720
SS = 4  # supersampling for smooth shapes
OUT = ROOT / "apps" / "templates"


def background(top, bottom, seed=1):
    """A dark, blurred 'arena' stand-in: a vertical gradient with soft blobs."""
    y = np.linspace(0, 1, H)[:, None, None]
    a, b = np.array(top, "f"), np.array(bottom, "f")
    img = np.broadcast_to(a * (1 - y) + b * y, (H, W, 3)).copy()
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[:H, :W]
    for _ in range(9):
        cx, cy, r = rng.uniform(0, W), rng.uniform(0, H), rng.uniform(80, 260)
        blob = np.exp(-((xx - cx) ** 2 + (yy - cy) ** 2) / (2 * r * r))[..., None]
        img += blob * rng.uniform(6, 22)
    im = Image.fromarray(np.clip(img, 0, 255).astype("uint8")).convert("RGBA")
    return im.filter(ImageFilter.GaussianBlur(6))


def light(color, radius):
    """A soft colored corner light (used with Screen blend)."""
    size = radius * 2
    yy, xx = np.mgrid[:size, :size]
    d = np.hypot(xx - radius, yy - radius) / radius
    alpha = np.clip(1 - d, 0, 1) ** 2 * 255
    im = Image.new("RGBA", (size, size), color)
    im.putalpha(Image.fromarray(alpha.astype("uint8")))
    return im


def band(color, width, height):
    """A horizontal light band, bright in the middle row and fading out."""
    y = np.abs(np.linspace(-1, 1, height))[:, None]
    x = np.abs(np.linspace(-1, 1, width))[None, :]
    alpha = np.clip(1 - y, 0, 1) ** 1.6 * np.clip(1 - x**4, 0, 1) * 255
    im = Image.new("RGBA", (width, height), color)
    im.putalpha(Image.fromarray(alpha.astype("uint8")))
    return im


def placeholder(w, h, label, radius=18):
    """A gray box that says what to drop in. Replace image keeps its frame."""
    im = Image.new("RGBA", (w * SS, h * SS))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, w * SS - 1, h * SS - 1), radius * SS,
                        fill=(70, 74, 84, 235))
    dash = 14 * SS
    for x in range(0, w * SS, dash * 2):
        d.line((x, 3 * SS, x + dash, 3 * SS), (190, 195, 205, 255), 2 * SS)
        d.line((x, h * SS - 3 * SS, x + dash, h * SS - 3 * SS), (190, 195, 205, 255), 2 * SS)
    im = im.resize((w, h), Image.Resampling.LANCZOS)
    return im, label


def arrows(up, color, size=120):
    """A double arrow (shape, so the direction is not told by color alone)."""
    im = Image.new("RGBA", (size * SS, size * SS))
    d = ImageDraw.Draw(im)
    s = size * SS
    for k in (0, 1):
        top = s * (0.08 + 0.42 * k)
        pts = [(s * 0.5, top), (s * 0.92, top + s * 0.4), (s * 0.08, top + s * 0.4)]
        if not up:
            pts = [(x, s - y) for x, y in pts]
        d.polygon(pts, fill=color)
    return im.resize((size, size), Image.Resampling.LANCZOS)


def ring(ok, size=150):
    """Allowed (green ring and check) or banned (red ring and slash)."""
    s = size * SS
    im = Image.new("RGBA", (s, s))
    d = ImageDraw.Draw(im)
    color = (40, 255, 110, 255) if ok else (255, 40, 60, 255)
    w = int(s * 0.07)
    d.ellipse((w, w, s - w, s - w), outline=color, width=w)
    if ok:
        d.line([(s * 0.62, s * 0.86), (s * 0.78, s * 0.98), (s * 0.99, s * 0.72)],
               fill=color, width=w, joint="curve")
    else:
        a = math.radians(45)
        c, r = s / 2, s / 2 - w
        d.line([(c - r * math.cos(a), c - r * math.sin(a)),
                (c + r * math.cos(a), c + r * math.sin(a))], fill=color, width=w)
    return im.resize((size, size), Image.Resampling.LANCZOS)


def arrow_right(color, w=180, h=110):
    im = Image.new("RGBA", (w * SS, h * SS))
    d = ImageDraw.Draw(im)
    W2, H2 = w * SS, h * SS
    d.polygon([(0, H2 * 0.32), (W2 * 0.6, H2 * 0.32), (W2 * 0.6, 0), (W2, H2 / 2),
               (W2 * 0.6, H2), (W2 * 0.6, H2 * 0.68), (0, H2 * 0.68)], fill=color)
    return im.resize((w, h), Image.Resampling.LANCZOS)


def title(text, y, size, color="#ffffff", spacing=4, font="Impact", effects=None, x=None,
          fit=0, words=None):
    layer = Layer(text.split("\n")[0].title()[:24] or "Title", text=text, font=font,
                  size=size, spacing=spacing, color=color, y=y,
                  effects=effects if effects is not None else {
                      "Drop Shadow": dict(STYLES["Drop Shadow"], distance=6, size=10),
                      "Stroke": dict(STYLES["Stroke"], color="#000000", size=4),
                  }, ordered=True, fit_width=fit, word_colors=words or {})
    w = layer.render(False)[0].width
    return Layer(**{**vars(layer), "x": (W - w) // 2 if x is None else x})


def glow_fx(preset, extra=None):
    fx = {"Outer Glow": glow_preset(preset)}
    if extra:
        fx.update(extra)
    return fx


def image_layer(name, im, x, y, effects=None, blend="Normal", opacity=100, locked=False):
    return Layer(name, im, x=x, y=y, effects=effects or {}, ordered=True,
                 blend=blend, opacity=opacity, locked=locked)


def box(name, w, h, x, y, effects=None):
    im, _ = placeholder(w, h, name)
    return image_layer(name, im, x, y, effects)


def corner_lights(left, right):
    return [
        image_layer("Corner light left", light(left, 360), -260, -260, blend="Screen", opacity=80),
        image_layer("Corner light right", light(right, 360), W - 460, H - 460, blend="Screen", opacity=80),
    ]


def how_good():
    layers = [image_layer("Background (drop a blurred frame)", background((10, 18, 14), (2, 6, 4), 2), 0, 0)]
    layers += corner_lights("#39ff14", "#c400ff")
    layers.append(image_layer("Light band", band("#39ff14", W, 150), 0, 120, blend="Screen", opacity=85))
    layers.append(title("HOW GOOD IS IT?", 18, 78, spacing=6))
    for i in range(3):
        layers.append(box(f"Icon {i + 1} (drop an icon)", 84, 84, 470 + i * 116, 150,
                          {"Stroke": dict(STYLES["Stroke"], size=3)}))
    layers.append(box("Equipment card (drop the card)", 360, 420, 460, 270,
                      glow_fx("Empatti Green", {"Stroke": dict(STYLES["Stroke"], size=3)})))
    layers.append(image_layer("Buff arrows", arrows(True, (0, 255, 102, 255)), 250, 380,
                              glow_fx("Buff Green")))
    layers.append(image_layer("Nerf arrows", arrows(False, (255, 24, 56, 255)), 910, 380,
                              glow_fx("Nerf Red")))
    return layers


def versus():
    layers = [image_layer("Background (drop a blurred frame)", background((14, 10, 24), (4, 2, 8), 3), 0, 0)]
    layers += corner_lights("#00e5ff", "#ff6600")
    layers.append(title("TOURNAMENT", 16, 70, spacing=8))
    layers.append(title("1V1 FINAL", 100, 40, color="#ffe600", font="Arial", spacing=6))
    layers.append(box("Player 1 character (drop, faces right)", 380, 520, 40, 170,
                      glow_fx("Ice Blue")))
    layers.append(box("Player 2 character (drop, faces left)", 380, 520, W - 420, 170,
                      glow_fx("Fire Orange")))
    layers.append(title("VS", 300, 220, color="#ffffff", spacing=0, effects={
        "Outer Glow": glow_preset("Legendary Gold"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=6),
    }))
    layers.append(title("PLAYER 1", 560, 44, x=60, font="Arial", fit=320))
    layers.append(title("PLAYER 2", 560, 44, x=W - 330, font="Arial", fit=320))
    layers.append(title("BLADE DANCER · 7 BOOKS", 615, 26, x=64, color="#00e5ff",
                        font="Arial", spacing=2, fit=320))
    layers.append(title("BEASTMASTER · 4 BOOKS", 615, 26, x=W - 326, color="#ff8a3d",
                        font="Arial", spacing=2, fit=320))
    layers.append(title("EPISODE 1", 660, 36, color="#cfd6e4", font="Arial", spacing=6))
    return layers


def amplification():
    layers = [image_layer("Background (drop a blurred frame)", background((12, 10, 26), (3, 3, 10), 4), 0, 0)]
    layers += corner_lights("#7a3cff", "#2f7bff")
    layers.append(title("AMPLIFICATION", 20, 84, spacing=6))
    layers.append(box("Before panel (drop the +0 window)", 420, 480, 70, 170,
                      glow_fx("Nerf Red", {"Stroke": dict(STYLES["Stroke"], color="#ff1838", size=3)})))
    layers.append(box("After panel (drop the +10 window)", 420, 480, W - 490, 170,
                      glow_fx("Buff Green", {"Stroke": dict(STYLES["Stroke"], color="#00ff66", size=3)})))
    layers.append(image_layer("Arrow", arrow_right((255, 230, 0, 255)), (W - 180) // 2, 360,
                              glow_fx("Legendary Gold")))
    return layers


def buff_nerf():
    layers = [image_layer("Background (drop a blurred frame)", background((8, 14, 22), (2, 4, 8), 5), 0, 0)]
    layers += corner_lights("#00ff66", "#ff1838")
    layers.append(title("BUFF & NERF", 18, 84, spacing=6,
                        words={"BUFF": "#24ed93", "NERF": "#ff3b3b"}))
    layers.append(title("UPDATE 0.0", 112, 38, color="#ffe600", font="Arial", spacing=6))
    for i in range(6):
        col, row = i % 3, i // 3
        x, y = 70 + col * 150, 210 + row * 220
        layers.append(box(f"Skill {i + 1} (drop an icon)", 110, 110, x, y,
                          {"Stroke": dict(STYLES["Stroke"], size=3)}))
        up = i % 2 == 0
        layers.append(image_layer(f"Skill {i + 1} {'buff' if up else 'nerf'} arrows",
                                  arrows(up, (0, 255, 102, 255) if up else (255, 24, 56, 255), 60),
                                  x + 25, y + 120, glow_fx("Buff Green" if up else "Nerf Red")))
    layers.append(box("Equipment panel (drop the card)", 420, 500, W - 500, 180,
                      glow_fx("Death Knight", {"Stroke": dict(STYLES["Stroke"], size=3)})))
    return layers


def blue_panel(w, h, seed=7):
    """The class rating panel: deep blue, lighter at the top, with a fine
    grain and faint diagonal lines, rounded corners and a light rim."""
    y = np.linspace(0, 1, h)[:, None, None]
    top, bottom = np.array((34, 78, 168), "f"), np.array((10, 26, 74), "f")
    img = np.broadcast_to(top * (1 - y) + bottom * y, (h, w, 3)).copy()
    rng = np.random.default_rng(seed)
    img += rng.normal(0, 5, (h, w, 1))
    yy, xx = np.mgrid[:h, :w]
    img += ((xx + yy) % 14 < 2)[..., None] * 6
    im = Image.fromarray(np.clip(img, 0, 255).astype("uint8")).convert("RGBA")
    mask = Image.new("L", (w * SS, h * SS))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * SS - 1, h * SS - 1), 22 * SS, fill=255)
    im.putalpha(mask.resize((w, h), Image.Resampling.LANCZOS))
    return im


def yellow_band(w, h):
    """The title band: yellow with a brighter top edge, slanted ends."""
    y = np.linspace(0, 1, h * SS)[:, None, None]
    top, bottom = np.array((255, 236, 90), "f"), np.array((246, 182, 20), "f")
    img = np.broadcast_to(top * (1 - y) + bottom * y, (h * SS, w * SS, 3))
    im = Image.fromarray(img.astype("uint8")).convert("RGBA")
    mask = Image.new("L", (w * SS, h * SS))
    cut = h * SS * 0.45
    ImageDraw.Draw(mask).polygon([(cut, 0), (w * SS, 0), (w * SS - cut, h * SS), (0, h * SS)],
                                 fill=255)
    im.putalpha(mask)
    return im.resize((w, h), Image.Resampling.LANCZOS)


def score_bar(value, w=300, h=26):
    """A 10-step score bar: filled steps yellow, the rest dark blue."""
    im = Image.new("RGBA", (w * SS, h * SS))
    d = ImageDraw.Draw(im)
    step = w * SS / 10
    for i in range(10):
        fill = (255, 214, 40, 255) if i < value else (12, 30, 80, 255)
        d.rounded_rectangle((i * step + SS * 2, 0, (i + 1) * step - SS * 2, h * SS - 1),
                            4 * SS, fill=fill)
    return im.resize((w, h), Image.Resampling.LANCZOS)


def class_rating():
    layers = [image_layer("Background (drop a blurred frame)", background((6, 12, 30), (2, 3, 10), 8), 0, 0)]
    layers += corner_lights("#2f7bff", "#ffd400")
    layers.append(image_layer("Rating panel", blue_panel(700, 560), 50, 120, {
        "Stroke": dict(STYLES["Stroke"], color="#8fc3ff", size=3),
        "Inner Glow": dict(new_effect("Inner Glow"), color="#5aa8ff", size=18, opacity=60),
        "Drop Shadow": dict(STYLES["Drop Shadow"], distance=10, size=18),
    }))
    layers.append(image_layer("Title band", yellow_band(620, 92), 90, 70, {
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=4),
        "Drop Shadow": dict(STYLES["Drop Shadow"], distance=6, size=10),
    }))
    layers.append(title("CLASS RATING", 82, 70, color="#0b1a46", x=150, spacing=4, effects={},
                        fit=500))
    stats = [("PVP DAMAGE", 9, True), ("SURVIVAL", 6, None), ("MOBILITY", 8, True),
             ("CONTROL", 5, False), ("SUPPORT", 7, None)]
    for i, (name, value, up) in enumerate(stats):
        y = 210 + i * 90
        layers.append(title(name, y, 40, x=90, font="Arial", spacing=2, fit=250))
        layers.append(image_layer(f"{name.title()} score", score_bar(value), 350, y + 10,
                                  {"Stroke": dict(STYLES["Stroke"], color="#000000", size=2)}))
        layers.append(title(f"{value}/10", y, 40, x=665, color="#ffd400", font="Arial", spacing=0))
        if up is not None:
            color = (0, 255, 102, 255) if up else (255, 24, 56, 255)
            layers.append(image_layer(f"{name.title()} {'buff' if up else 'nerf'} arrows",
                                      arrows(up, color, 44), 770 - 18, y,
                                      glow_fx("Buff Green" if up else "Nerf Red")))
    layers.append(box("Class character (drop, transparent PNG)", 380, 560, W - 440, 120,
                      glow_fx("Legendary Gold")))
    layers.append(title("BLADE DANCER", 640, 52, x=W - 430, color="#ffd400", fit=360, effects={
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=4),
        "Outer Glow": glow_preset("Legendary Gold"),
    }))
    return layers


def bookless():
    layers = [image_layer("Background (drop a blurred frame)", background((10, 12, 20), (2, 3, 6), 6), 0, 0)]
    layers += corner_lights("#00e5ff", "#c400ff")
    layers.append(title("EPISODE 3", 18, 64, spacing=8))
    for i in range(5):
        ok = i < 3
        x = 95 + i * 225
        layers.append(box(f"{'Allowed' if ok else 'Banned'} icon {i + 1} (drop an icon)", 110, 110, x + 20, 300))
        layers.append(image_layer(f"{'Allowed' if ok else 'Banned'} ring {i + 1}", ring(ok), x, 280,
                                  glow_fx("Buff Green" if ok else "Nerf Red")))
    layers.append(title("NO BOOK TOURNAMENT", 560, 72, color="#ffffff", spacing=6, effects={
        "Outer Glow": glow_preset("Ice Blue"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=4),
    }))
    return layers


def pack_bg(name):
    return image_layer(f"Background: {name} (or drop a blurred frame)", pack_background(name, (W, H)), 0, 0)


def strongest_class():
    layers = [pack_bg("Golden Legendary")]
    layers.append(title("STRONGEST CLASS?", 18, 84, spacing=6, effects={
        "Outer Glow": glow_preset("Legendary Gold"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=5),
    }))
    layers.append(box("Class character (drop, transparent PNG)", 420, 540, (W - 420) // 2, 150,
                      glow_fx("Legendary Gold")))
    layers.append(title("?", 220, 260, x=90, color="#ffd400", spacing=0))
    layers.append(title("?", 220, 260, x=W - 200, color="#ffd400", spacing=0))
    layers.append(title("SEASON 1", 660, 34, color="#ffe28a", font="Arial", spacing=8))
    return layers


def new_update():
    layers = [pack_bg("Blue Ice")]
    layers.append(title("NEW UPDATE", 20, 96, spacing=8, words={"NEW": "#00e5ff"}, effects={
        "Outer Glow": glow_preset("Ice Blue"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=5),
    }))
    layers.append(title("VERSION 0.0", 132, 36, color="#bff6ff", font="Arial", spacing=6))
    for i in range(3):
        layers.append(box(f"Change {i + 1} (drop a screenshot)", 360, 360, 60 + i * 400, 220,
                          glow_fx("Ice Blue", {"Stroke": dict(STYLES["Stroke"], size=3)})))
    return layers


def equipment_showcase():
    layers = [pack_bg("Purple Magic")]
    layers.append(title("EQUIPMENT SHOWCASE", 18, 72, spacing=6, effects={
        "Outer Glow": glow_preset("Death Knight"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=4),
    }, fit=1180))
    layers.append(box("Character (drop, transparent PNG)", 380, 560, 60, 140, glow_fx("Death Knight")))
    for i in range(6):
        col, row = i % 3, i // 3
        layers.append(box(f"Item {i + 1} (drop an icon)", 150, 150, 560 + col * 220, 180 + row * 240,
                          {"Stroke": dict(STYLES["Stroke"], color="#c400ff", size=3)}))
    return layers


def tournament_final():
    layers = [pack_bg("Dual Color VS")]
    layers.append(title("GRAND FINAL", 18, 90, spacing=8, effects={
        "Outer Glow": glow_preset("Legendary Gold"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=5),
    }))
    layers.append(box("Player 1 character (drop, faces right)", 380, 500, 40, 170, glow_fx("Ice Blue")))
    layers.append(box("Player 2 character (drop, faces left)", 380, 500, W - 420, 170,
                      glow_fx("Fire Orange")))
    layers.append(title("VS", 320, 200, spacing=0, effects={
        "Outer Glow": glow_preset("Legendary Gold"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=6),
    }))
    layers.append(title("PLAYER 1", 630, 44, x=60, font="Arial", fit=340))
    layers.append(title("PLAYER 2", 630, 44, x=W - 360, font="Arial", fit=340))
    return layers


def best_build():
    layers = [pack_bg("Dark Green")]
    layers.append(title("BEST BUILD", 18, 96, spacing=8, effects={
        "Outer Glow": glow_preset("Empatti Green"),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=5),
    }))
    layers.append(box("Character (drop, transparent PNG)", 400, 540, W - 460, 150,
                      glow_fx("Empatti Green")))
    for i, label in enumerate(("WEAPON", "ARMOR", "BOOKS")):
        y = 170 + i * 170
        layers.append(box(f"{label.title()} (drop an icon)", 130, 130, 80, y,
                          {"Stroke": dict(STYLES["Stroke"], color="#24ed93", size=3)}))
        layers.append(title(label, y + 40, 52, x=240, font="Arial", spacing=4))
    return layers


def bold_title(text, y, size, preset, spacing=8, **kw):
    return title(text, y, size, spacing=spacing, effects={
        "Outer Glow": glow_preset(preset),
        "Stroke": dict(STYLES["Stroke"], color="#000000", size=5),
    }, **kw)


def class_comparison():
    layers = [pack_bg("Dual Color VS")]
    layers.append(bold_title("WHICH IS BETTER?", 18, 78, "Legendary Gold", fit=1180))
    layers.append(box("Class A (drop, transparent PNG)", 400, 480, 60, 150, glow_fx("Ice Blue")))
    layers.append(box("Class B (drop, transparent PNG)", 400, 480, W - 460, 150, glow_fx("Fire Orange")))
    layers.append(title("CLASS A", 640, 46, x=80, font="Arial", fit=360))
    layers.append(title("CLASS B", 640, 46, x=W - 440, font="Arial", fit=360))
    for i, stat in enumerate(("DAMAGE", "DEFENSE", "SPEED")):
        y = 250 + i * 110
        layers.append(title(stat, y, 40, font="Arial", spacing=6))
        layers.append(image_layer(f"{stat.title()} bar A", score_bar(7, 150, 20), 462, y + 54))
        layers.append(image_layer(f"{stat.title()} bar B", score_bar(5, 150, 20), 668, y + 54))
    return layers


def book_showcase():
    layers = [pack_bg("Fantasy Particles")]
    layers.append(bold_title("BEST BOOKS", 18, 96, "Death Knight"))
    for i in range(4):
        x = 70 + i * 290
        layers.append(box(f"Book {i + 1} (drop an icon)", 220, 220, x, 200,
                          glow_fx("Death Knight", {"Stroke": dict(STYLES["Stroke"], size=3)})))
        layers.append(title(f"BOOK {i + 1}", 450, 38, x=x + 20, font="Arial", fit=180))
        layers.append(title("+0%", 510, 46, x=x + 50, color="#39ff14", spacing=2))
    layers.append(title("FOR EVERY CLASS", 640, 34, color="#e7c8ff", font="Arial", spacing=8))
    return layers


def solo_dungeon():
    layers = [pack_bg("Dark Arena")]
    layers.append(image_layer("Red light", light("#ff1838", 420), W - 640, -200, blend="Screen", opacity=70))
    layers.append(box("Character (drop, transparent PNG)", 420, 560, 50, 150, glow_fx("Nerf Red")))
    layers.append(bold_title("SOLO", 120, 150, "Fire Orange", spacing=10, x=560))
    layers.append(bold_title("DUNGEON", 290, 110, "Nerf Red", spacing=8, x=530, fit=700))
    layers.append(title("NO HEALER · NO PARTY", 430, 38, x=560, color="#ffb3b3", font="Arial", fit=640))
    layers.append(box("Boss (drop, optional)", 200, 200, W - 260, 500, glow_fx("Nerf Red")))
    return layers


def arena_highlights():
    layers = [pack_bg("Motion Blur Background")]
    layers.append(bold_title("ARENA HIGHLIGHTS", 18, 80, "Empatti Green", fit=1180))
    layers.append(box("Best moment (drop a frame)", 760, 430, 40, 160,
                      glow_fx("Empatti Green", {"Stroke": dict(STYLES["Stroke"], size=4)})))
    for i in range(2):
        layers.append(box(f"Moment {i + 2} (drop a frame)", 400, 200, 840, 160 + i * 230,
                          {"Stroke": dict(STYLES["Stroke"], color="#39ff14", size=3)}))
    layers.append(title("TOP 10", 620, 64, x=60, color="#39ff14", spacing=6))
    return layers


def worst_class():
    layers = [pack_bg("Red Fire")]
    layers.append(bold_title("WORST CLASS?", 18, 100, "Nerf Red"))
    layers.append(box("Class character (drop, transparent PNG)", 400, 490, (W - 400) // 2, 150,
                      glow_fx("Nerf Red")))
    layers.append(image_layer("Down arrows left", arrows(False, "#ff1838"), 150, 300))
    layers.append(image_layer("Down arrows right", arrows(False, "#ff1838"), W - 270, 300))
    layers.append(title("NERFED AGAIN", 662, 40, color="#ffd0d0", font="Arial", spacing=8))
    return layers


def one_v_one():
    layers = [pack_bg("Golden Legendary")]
    layers.append(bold_title("1V1 TOURNAMENT", 18, 84, "Legendary Gold", fit=1180))
    layers.append(box("Player 1 (drop, faces right)", 400, 480, 40, 160, glow_fx("Empatti Green")))
    layers.append(box("Player 2 (drop, faces left)", 400, 480, W - 440, 160, glow_fx("Death Knight")))
    layers.append(bold_title("0 - 0", 300, 130, "Legendary Gold", spacing=4))
    layers.append(title("BO5 · ROUND 1", 460, 36, color="#ffe28a", font="Arial", spacing=6))
    layers.append(title("PLAYER 1", 656, 44, x=60, font="Arial", fit=360))
    layers.append(title("PLAYER 2", 656, 44, x=W - 380, font="Arial", fit=360))
    return layers


def amplification_before_after():
    layers = [pack_bg("Purple Magic")]
    layers.append(bold_title("AMPLIFICATION", 18, 84, "Legendary Gold", fit=1180))
    layers.append(box("Before (drop the item)", 360, 360, 90, 170, glow_fx("Ice Blue")))
    layers.append(box("After (drop the item)", 360, 360, W - 450, 170, glow_fx("Legendary Gold")))
    layers.append(image_layer("Arrow", arrow_right("#ffd400", 220, 130), (W - 220) // 2, 285,
                              glow_fx("Legendary Gold")))
    layers.append(bold_title("+0", 545, 80, "Ice Blue", spacing=2, x=230))
    layers.append(bold_title("+10", 545, 80, "Legendary Gold", spacing=2, x=W - 340))
    layers.append(title("ATTACK 120", 650, 36, x=150, font="Arial", fit=240))
    layers.append(title("ATTACK 185", 650, 36, x=W - 390, color="#ffe28a", font="Arial", fit=240))
    return layers


TEMPLATES = {
    "How Good Is It": how_good,
    "Tournament VS": versus,
    "Amplification": amplification,
    "Buff and Nerf": buff_nerf,
    "Bookless Tournament": bookless,
    "Class Rating": class_rating,
    "Strongest Class": strongest_class,
    "New Update": new_update,
    "Equipment Showcase": equipment_showcase,
    "Tournament Final": tournament_final,
    "Best Build": best_build,
    "Class Comparison": class_comparison,
    "Book Showcase": book_showcase,
    "Solo Dungeon": solo_dungeon,
    "Arena Highlights": arena_highlights,
    "Worst Class": worst_class,
    "1v1 Tournament": one_v_one,
    "Amplification Before After": amplification_before_after,
}


def main():
    app = QGuiApplication.instance() or QGuiApplication(sys.argv[:1])  # noqa: F841
    OUT.mkdir(exist_ok=True, parents=True)
    for name, build in TEMPLATES.items():
        doc = Document((W, H), build())
        path = OUT / f"{name}.pattimage"
        doc.save(path)
        # A small picture for the template gallery.
        preview = doc.render().convert("RGB")
        preview.thumbnail((320, 180))
        preview.save(OUT / f"{name}.jpg", quality=88)
        print("wrote", path.relative_to(ROOT), len(doc.layers), "layers")
    _ = new_effect  # (kept for template authors: new_effect(kind) gives defaults)


if __name__ == "__main__":
    main()
