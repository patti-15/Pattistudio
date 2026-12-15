"""Animate a thumbnail: one Pattimage document -> an editable Patti'studio scene.

Every visible layer becomes its own PNG (styled: glow, stroke, shadow are kept)
on its own video track of an MLT project, with a "Size, Position & Rotate"
(affineSizePosition) filter whose keyframes move it in. Nothing is flattened:
in Patti'studio each layer, start time, duration and easing can be changed in
Properties / Keyframes. The layers are not merged into one picture.

Moves (the Empatti brief, "Kapağı hareketlendir"):
- background: slow push-in over the whole scene
- layers on the left / right third: slide in from that side
- a big short title such as "VS": grows from small, overshoots and settles (back out)
- other text: drops in and fades in
- lights (Screen / Plus / Add layers) and the rest: fade in, center ones grow
"""

import re
from dataclasses import dataclass
from pathlib import Path
from xml.sax.saxutils import escape, quoteattr

import numpy as np
from PIL import Image

# MLT keyframe easing marks (mlt_animation): '' linear, 'h' cubic out,
# 'w' back out, '$' smooth natural.
EASE_OUT = "h"
BACK_OUT = "w"

# Motion styles: the easing of each kind of move ('q' exponential out, 'z'
# elastic out, 'C' bounce out). Smooth is the original look.
STYLES = {
    "Smooth": {"slide": EASE_OUT, "pop": BACK_OUT, "text": EASE_OUT, "center": EASE_OUT},
    "Snappy": {"slide": "q", "pop": BACK_OUT, "text": "q", "center": "q"},
    "Bounce": {"slide": "C", "pop": "z", "text": "C", "center": BACK_OUT},
    "Elastic": {"slide": "z", "pop": "z", "text": "z", "center": "z"},
}
SWEEP = "Light sweep"


@dataclass
class Move:
    name: str
    kind: str
    start: int  # frame the move starts
    length: int  # frames it takes
    rect: tuple  # final x, y, w, h in pixels
    opacity: float  # final opacity 0..1
    png: str


def _safe(name):
    return re.sub(r"[^\w -]", "_", name)[:40].strip() or "Layer"


def classify(layer, size):
    w, h = size
    if layer.image is not None and layer.x <= 0 and layer.y <= 0:
        lw = layer.width or layer.image.width
        lh = layer.height or layer.image.height
        if lw >= w * 0.95 and lh >= h * 0.95:
            return "background"
    if layer.blend in ("Screen", "Plus", "Add", "Lighten"):
        return "light"
    if layer.image is None:
        text = layer.text.strip()
        if len(text) <= 4 and layer.size >= 120:
            return "pop"
        return "text"
    return "image"


def plan(doc, fps=30, seconds=4.0):
    """The moves of every visible layer, bottom to top, before any file is written."""
    w, _h = doc.size
    moves, slot = [], {"background": 0.0, "light": 0.15, "image": 0.3, "pop": 0.9,
                       "text": 1.2}
    count = {}
    for layer in doc.layers:
        if not layer.visible:
            continue
        image, (x, y) = layer.render(True)
        kind = classify(layer, doc.size)
        n = count.get(kind, 0)
        count[kind] = n + 1
        start = slot[kind] + n * (0.15 if kind in ("image", "text") else 0.05)
        length = {"background": seconds, "light": 0.6, "image": 0.55, "pop": 0.45,
                  "text": 0.4}[kind]
        if kind == "image":
            center = x + image.width / 2
            kind = "left" if center < w / 3 else "right" if center > w * 2 / 3 else "center"
        moves.append(Move(layer.name, kind, round(start * fps), max(1, round(length * fps)),
                          (x, y, image.width, image.height), layer.opacity / 100, ""))
        moves[-1].image = image
    return moves


def _rect(x, y, w, h, o):
    return f"{x:.1f} {y:.1f} {w:.1f} {h:.1f} {o:.3f}"


def keyframes(move, size, total, style="Smooth"):
    """MLT transition.rect keyframes for one move."""
    W, _H = size
    ease = STYLES[style]
    x, y, w, h = move.rect
    o = move.opacity
    s, e = move.start, move.start + move.length
    end = _rect(x, y, w, h, o)
    if move.kind == "background":
        k = 1.08
        zw, zh = w * k, h * k
        zoom = _rect(x - (zw - w) / 2, y - (zh - h) / 2, zw, zh, o)
        return f"0={end};{max(total - 1, 1)}={zoom}"
    if move.kind in ("left", "right"):
        off = -(x + w) - 20 if move.kind == "left" else W - x + 20
        first = _rect(x + off, y, w, h, o)
        return f"0={first};{s}{ease['slide']}={first};{e}={end}"
    if move.kind == "pop":
        # Grows from small, overshoots a little and settles (back out).
        k = 0.25
        small = _rect(x + w * (1 - k) / 2, y + h * (1 - k) / 2, w * k, h * k, 0)
        return f"0={small};{s}{ease['pop']}={small};{e}={end}"
    if move.kind == "text":
        first = _rect(x, y - 30, w, h, 0)
        return f"0={first};{s}{ease['text']}={first};{e}={end}"
    if move.kind == "center":
        k = 0.7
        small = _rect(x + w * (1 - k) / 2, y + h * (1 - k) / 2, w * k, h * k, 0)
        return f"0={small};{s}{ease['center']}={small};{e}={end}"
    if move.kind == "sweep":
        # A band of light crosses the whole picture once, left to right.
        before = _rect(-w - 10, y, w, h, o)
        after = _rect(W + 10, y, w, h, o)
        return f"0={before};{s}={before};{e}={after}"
    # light: fade in
    hidden = _rect(x, y, w, h, 0)
    return f"0={hidden};{s}={hidden};{e}={end}"


def sweep_band(height, width=None):
    """A slanted, soft white band (drawn, no assets) for the light sweep."""
    width = width or max(8, height // 2)
    yy, xx = np.mgrid[:height, :width]
    # 20 degree slant: the band's center moves right going up.
    center = width / 2 + (height / 2 - yy) * 0.36 * width / height * 1.2
    d = np.abs(xx - center) / (width * 0.22)
    alpha = np.clip(1 - d, 0, 1) ** 1.5 * 150
    im = Image.new("RGBA", (width, height), (255, 255, 255, 0))
    im.putalpha(Image.fromarray(alpha.astype("uint8")))
    return im


def export_scene(doc, folder, title="Thumbnail", fps=30, seconds=4.0, style="Smooth",
                 sweep=False):
    """Write the layer PNGs and '<title> Motion.mlt' into `folder`; return the
    .mlt path. `style` picks the easing (STYLES); `sweep` adds a light band
    that crosses the picture after the last layer has landed."""
    if style not in STYLES:
        raise ValueError(f"Unknown motion style {style}")
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    W, H = doc.size
    W -= W % 2
    H -= H % 2
    total = max(1, round(seconds * fps))
    moves = plan(doc, fps, seconds)
    if not moves:
        raise ValueError("Add a visible layer before animating.")
    if sweep:
        band = sweep_band(H)
        start = min(max(m.start + m.length for m in moves if m.kind != "background"),
                    max(total - round(0.7 * fps), 0)) if len(moves) > 1 else 0
        move = Move(SWEEP, "sweep", start, max(1, min(round(0.6 * fps), total - start - 1)),
                    (0, 0, band.width, H), 1.0, "")
        move.image = band
        moves.append(move)
    for i, move in enumerate(moves):
        move.png = f"{i:02d} {_safe(move.name)}.png"
        move.image.save(folder / move.png)
    out = [
        '<?xml version="1.0" encoding="utf-8"?>',
        (f'<mlt LC_NUMERIC="C" version="7.0.0" title={quoteattr(title + " Motion")} '
        'producer="main_bin">'),
        (f'  <profile description="{W}x{H} {fps} fps" width="{W}" height="{H}" progressive="1" '
        f'sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="{W}" '
        f'display_aspect_den="{H}" frame_rate_num="{fps}" frame_rate_den="1" colorspace="709"/>'),
        '  <playlist id="main_bin">',
        '    <property name="xml_retain">1</property>',
        '  </playlist>',
        f'  <producer id="black" in="0" out="{total - 1}">',
        f'    <property name="length">{total}</property>',
        '    <property name="mlt_service">color</property>',
        '    <property name="resource">#ff000000</property>',
        '    <property name="mlt_image_format">rgba</property>',
        '  </producer>',
        '  <playlist id="background">',
        f'    <entry producer="black" in="0" out="{total - 1}"/>',
        '  </playlist>',
    ]
    for i, move in enumerate(moves):
        rect = keyframes(move, (W, H), total, style)
        out += [
            f'  <producer id="producer{i}" in="0" out="{total - 1}">',
            f'    <property name="length">{total}</property>',
            f'    <property name="resource">{escape(move.png)}</property>',
            '    <property name="mlt_service">qimage</property>',
            '    <property name="ttl">1</property>',
            '    <property name="aspect_ratio">1</property>',
            f'    <property name="shotcut:caption">{escape(move.name)}</property>',
            # Without in/out the filter's keyframes drift (MLT counts them
            # against a zero length).
            f'    <filter id="filter{i}" in="0" out="{total - 1}">',
            '      <property name="mlt_service">affine</property>',
            '      <property name="shotcut:filter">affineSizePosition</property>',
            '      <property name="background">color:#00000000</property>',
            '      <property name="transition.fill">1</property>',
            '      <property name="transition.distort">1</property>',
            '      <property name="transition.b_alpha">0</property>',
            '      <property name="transition.threads">0</property>',
            f'      <property name="transition.rect">{rect}</property>',
            f'      <property name="pattistudio:motion">{move.kind}</property>',
            '    </filter>',
            '  </producer>',
            f'  <playlist id="playlist{i}">',
            '    <property name="shotcut:video">1</property>',
            f'    <property name="shotcut:name">V{i + 1} {escape(move.name[:24])}</property>',
            f'    <entry producer="producer{i}" in="0" out="{total - 1}"/>',
            '  </playlist>',
        ]
    out += [
        f'  <tractor id="tractor0" title={quoteattr(title + " Motion")} in="0" out="{total - 1}">',
        '    <property name="shotcut">1</property>',
        '    <track producer="background"/>',
    ]
    out += [f'    <track producer="playlist{i}"/>' for i in range(len(moves))]
    for i in range(len(moves)):
        out += [
            '    <transition>',
            '      <property name="a_track">0</property>',
            f'      <property name="b_track">{i + 1}</property>',
            '      <property name="mlt_service">qtblend</property>',
            '      <property name="threads">0</property>',
            '      <property name="disable">0</property>',
            '    </transition>',
        ]
    out += ['  </tractor>', '</mlt>', '']
    path = folder / f"{_safe(title)} Motion.mlt"
    path.write_text("\n".join(out), encoding="utf-8")
    return path
