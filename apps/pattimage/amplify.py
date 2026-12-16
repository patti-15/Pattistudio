"""Amplification counter (Empatti brief, E): attempts, gold, signs, successes,
failures and the current level, computed from timed events, as a transparent
overlay clip for Patti'studio.

Manual entry first: each event is a time, success or failure, the gold and
signs it cost, and optionally the level after it (otherwise success = +1,
failure = unchanged). The same event entered twice within a few frames is
counted once. The overlay is an MLT file: one PNG per state, shown from its
event to the next, plus a "+10" celebration track. Put it on a track above the
gameplay in Patti'studio (File > Open, or drag it in).
"""

from dataclasses import dataclass, replace
from pathlib import Path
from xml.sax.saxutils import escape

import cv2
import numpy as np
from PIL import Image

from .engine import STYLES, Document, Layer, glow_preset


@dataclass(frozen=True)
class Event:
    seconds: float
    success: bool
    gold: int = 0
    signs: int = 0
    level: int | None = None  # level after the event; None = automatic


@dataclass(frozen=True)
class State:
    seconds: float
    attempts: int = 0
    successes: int = 0
    failures: int = 0
    gold: int = 0
    signs: int = 0
    level: int = 0
    celebrate: bool = False  # reached +10 at this event


def parse_time(text):
    """'1:05.5', '65.5' or '0:01:05' -> seconds."""
    parts = [float(p) for p in str(text).strip().split(":")]
    if not parts or any(p < 0 for p in parts) or len(parts) > 3:
        raise ValueError(f"Invalid time: {text}")
    seconds = 0.0
    for p in parts:
        seconds = seconds * 60 + p
    return seconds


def format_time(seconds):
    """65.5 -> '1:05.5' (the dialog's time format)."""
    m, sec = divmod(max(seconds, 0.0), 60)
    text = f"{int(m)}:{sec:04.1f}"
    return text.removesuffix(".0")


def suggest_times(path, sample_fps=10.0, min_gap=1.5, region=None, limit=200):
    """Moments worth checking in a recording: frames where the picture (or
    `region`, (x, y, w, h) in 0..1) suddenly changes a lot, such as the flash
    of an amplification result. Only suggestions: the user marks success or
    failure. Runs locally (OpenCV); nothing leaves the computer."""
    from .video_cutout import open_video

    video = open_video(path)
    if not video.isOpened():
        raise ValueError(f"Cannot read the video {Path(path).name}.")
    fps = video.get(cv2.CAP_PROP_FPS) or 30.0
    step = max(1, round(fps / sample_fps))
    diffs, times, previous, index = [], [], None, 0
    try:
        while True:
            ok = video.grab()
            if not ok:
                break
            if index % step == 0:
                ok, frame = video.retrieve()
                if not ok:
                    break
                if region:
                    h, w = frame.shape[:2]
                    x, y, rw, rh = region
                    frame = frame[int(y * h):int((y + rh) * h), int(x * w):int((x + rw) * w)]
                small = cv2.resize(cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY), (160, 90),
                                   interpolation=cv2.INTER_AREA).astype("f")
                if previous is not None:
                    diffs.append(float(np.abs(small - previous).mean()))
                    times.append(index / fps)
                previous = small
            index += 1
    finally:
        video.release()
    if not diffs:
        return []
    d = np.array(diffs)
    threshold = max(float(np.median(d) + 4 * d.std()), 12.0)
    out = []
    for t, value in zip(times, d, strict=True):
        if value >= threshold and (not out or t - out[-1] >= min_gap):
            out.append(t)
            if len(out) >= limit:
                break
    return out


def compute(events, start_level=0, fps=30, goal=10, dedupe_frames=6):
    """States in time order, starting with the state before the first event."""
    states = [State(0.0, level=start_level)]
    last = None
    for e in sorted(events, key=lambda e: e.seconds):
        if (last is not None and e.success == last.success and e.gold == last.gold
                and e.signs == last.signs
                and abs(e.seconds - last.seconds) * fps <= dedupe_frames):
            continue  # the same notice seen on consecutive frames
        last = e
        s = states[-1]
        level = e.level if e.level is not None else s.level + (1 if e.success else 0)
        states.append(replace(
            s,
            seconds=e.seconds,
            attempts=s.attempts + 1,
            successes=s.successes + (1 if e.success else 0),
            failures=s.failures + (0 if e.success else 1),
            gold=s.gold + e.gold,
            signs=s.signs + e.signs,
            level=level,
            celebrate=e.success and level >= goal > s.level,
        ))
    return states


def _thousands(n):
    return f"{n:,}".replace(",", ".")


def panel(state, scale=1.0, accent="#ffe600"):
    """The counter as an editable Pattimage document (transparent)."""
    k = scale
    W, H = round(520 * k), round(230 * k)
    bg = Image.new("RGBA", (W, H), (8, 10, 18, 200))
    fx = {"Stroke": dict(STYLES["Stroke"], color="#000000", size=max(2, round(3 * k)))}

    def text(name, value, x, y, size, color="#ffffff"):
        return Layer(name, text=value, font="Arial", size=max(8, round(size * k)), color=color,
                     x=round(x * k), y=round(y * k), effects=dict(fx), ordered=True)

    layers = [
        Layer("Panel", bg, effects={"Stroke": dict(STYLES["Stroke"], color=accent,
                                                   size=max(2, round(3 * k)),
                                                   position="Inside")}, ordered=True),
        text("Level", f"+{state.level}", 20, 6, 92, accent),
        text("Attempts", f"ATTEMPTS  {state.attempts}", 200, 18, 30),
        text("Success", f"✔ {state.successes}", 200, 64, 30, "#00ff66"),
        text("Fail", f"✖ {state.failures}", 330, 64, 30, "#ff1838"),
        text("Gold", f"GOLD  {_thousands(state.gold)}", 20, 128, 30, "#ffd34d"),
        text("Signs", f"SIGNS  {state.signs}", 20, 172, 30, "#9ad7ff"),
    ]
    return Document((W, H), layers)


def celebration(scale=1.0, goal=10):
    layer = Layer("Celebrate", text=f"+{goal}!", font="Impact", size=round(200 * scale),
                  color="#ffffff", ordered=True,
                  effects={"Outer Glow": glow_preset("Legendary Gold", round(720 * scale)),
                           "Stroke": dict(STYLES["Stroke"], color="#000000",
                                          size=max(2, round(5 * scale)))})
    image, _ = layer.render(True)
    return image


def export_counter(states, folder, size=(1920, 1080), fps=30, seconds=None, corner="top-left",
                   goal=10):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    W, H = size
    scale = H / 1080 * 1.0
    total = round((seconds or (states[-1].seconds + 5)) * fps)
    margin = round(40 * H / 1080)
    entries, producers = [], []
    for i, state in enumerate(states):
        start = round(state.seconds * fps)
        end = round(states[i + 1].seconds * fps) if i + 1 < len(states) else total
        if end <= start:
            continue
        png = f"counter {i:03d}.png"
        image = panel(state, scale).render()
        image.save(folder / png)
        x = margin if "left" in corner else W - image.width - margin
        y = margin if "top" in corner else H - image.height - margin
        producers.append((f"c{i}", png, end - start, (x, y, image.width, image.height)))
        entries.append((f"c{i}", start, end - start))
    party = []
    for state in states:
        if state.celebrate:
            png = "celebrate.png"
            image = celebration(scale, goal)
            image.save(folder / png)
            start = round(state.seconds * fps)
            length = round(1.5 * fps)
            party.append((start, length, (W - image.width) // 2, (H - image.height) // 2,
                          image.width, image.height, png))
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<mlt LC_NUMERIC="C" version="7.0.0" title="Amplification Counter">',
           (f'  <profile description="{W}x{H} {fps} fps" width="{W}" height="{H}" '
            f'progressive="1" sample_aspect_num="1" sample_aspect_den="1" '
            f'display_aspect_num="{W}" display_aspect_den="{H}" frame_rate_num="{fps}" '
            'frame_rate_den="1" colorspace="709"/>'),
           f'  <producer id="clear" in="0" out="{total - 1}">',
           f'    <property name="length">{total}</property>',
           '    <property name="mlt_service">color</property>',
           '    <property name="resource">#00000000</property>',
           '    <property name="mlt_image_format">rgba</property>',
           '  </producer>',
           '  <playlist id="base">',
           f'    <entry producer="clear" in="0" out="{total - 1}"/>',
           '  </playlist>']

    def image_producer(pid, png, length, rect):
        x, y, w, h = rect
        return [f'  <producer id="{pid}" in="0" out="{length - 1}">',
                f'    <property name="length">{length}</property>',
                f'    <property name="resource">{escape(png)}</property>',
                '    <property name="mlt_service">qimage</property>',
                '    <property name="ttl">1</property>',
                f'    <filter in="0" out="{length - 1}">',
                '      <property name="mlt_service">affine</property>',
                '      <property name="shotcut:filter">affineSizePosition</property>',
                '      <property name="background">color:#00000000</property>',
                '      <property name="transition.fill">1</property>',
                '      <property name="transition.distort">1</property>',
                '      <property name="transition.b_alpha">0</property>',
                f'      <property name="transition.rect">{x} {y} {w} {h} 1</property>',
                '    </filter>',
                '  </producer>']

    for pid, png, length, rect in producers:
        out += image_producer(pid, png, length, rect)
    out.append('  <playlist id="counter">')
    pos = 0
    for pid, start, length in entries:
        if start > pos:
            out.append(f'    <blank length="{start - pos}"/>')
        out.append(f'    <entry producer="{pid}" in="0" out="{length - 1}"/>')
        pos = start + length
    out.append('  </playlist>')
    for j, (start, length, x, y, w, h, png) in enumerate(party):
        out += image_producer(f"p{j}", png, length, (x, y, w, h))
    out.append('  <playlist id="party">')
    pos = 0
    for j, (start, length, *_rest) in enumerate(party):
        if start > pos:
            out.append(f'    <blank length="{start - pos}"/>')
        out.append(f'    <entry producer="p{j}" in="0" out="{length - 1}"/>')
        pos = start + length
    out += ['  </playlist>',
            f'  <tractor id="tractor0" in="0" out="{total - 1}">',
            '    <track producer="base"/>', '    <track producer="counter"/>',
            '    <track producer="party"/>']
    for b in (1, 2):
        out += ['    <transition>', '      <property name="a_track">0</property>',
                f'      <property name="b_track">{b}</property>',
                '      <property name="mlt_service">qtblend</property>', '    </transition>']
    out += ['  </tractor>', '</mlt>', '']
    path = folder / "Amplification Counter.mlt"
    path.write_text("\n".join(out), encoding="utf-8")
    return path
