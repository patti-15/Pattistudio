#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Gaming Toolkit: Animated Path (pattistudio_path) with the bundled melt.

- The reveal follows the timeline: at half the duration (linear easing) the
  route is drawn to half its length, at the end it is complete, and seeking
  to a frame directly gives the same picture as playing up to it.
- The speed along the route is even although its points are unevenly
  spaced.
- A preview-sized render (960x540, as the player asks for) matches the
  1080p export scaled down: same positions, same widths.
- Dashed lines have gaps; the arrow is drawn at the tip.

    xvfb-run -a python3 tests/engine/test_animated_path.py --melt melt
"""

import argparse
import os
import subprocess
import sys
import tempfile

XML = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="1920" height="1080" frame_rate_num="30" frame_rate_den="1" progressive="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" colorspace="709"/>
  <producer id="bg"><property name="resource">#ff202020</property><property name="mlt_service">color</property><property name="length">90</property>
    <filter>
      <property name="mlt_service">pattistudio_path</property>
      <property name="points">{points}</property>
      <property name="curved">0</property>
      <property name="style">{style}</property>
      <property name="color">#ffff0000</property>
      <property name="width">12</property>
      <property name="glow">0</property>
      <property name="outline_width">0</property>
      <property name="arrow">{arrow}</property>
      <property name="arrow_follow">1</property>
      <property name="arrow_size">40</property>
      <property name="arrow_color">#ff00ff00</property>
      <property name="progress_mode">auto</property>
      <property name="duration">2</property>
      <property name="delay">0</property>
      <property name="easing">linear</property>
      <property name="fade_in">0</property>
      <property name="fade_out">0</property>
      <property name="dash_length">3</property>
      <property name="dash_gap">2</property>
    </filter>
  </producer>
  <playlist id="v1"><entry producer="bg" in="0" out="89"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
"""

# A straight route across the middle with a short first leg (uneven spacing).
POINTS = "0.1,0.5;0.15,0.5;0.9,0.5"


def render(melt, tmp, name, frame, size=None, **kw):
    params = dict(points=POINTS, style="solid", arrow=0)
    params.update(kw)
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w") as f:
        f.write(XML.format(**params))
    out = os.path.join(tmp, name)
    os.makedirs(out, exist_ok=True)
    cmd = [melt, "-silent", xml, "in=%d" % frame, "out=%d" % frame, "-consumer",
           "avformat:" + os.path.join(out, "%03d.png"), "vcodec=png", "pix_fmt=rgb24"]
    if size:
        cmd += ["width=%d" % size[0], "height=%d" % size[1]]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=180)
    frames = sorted(os.listdir(out))
    if not frames:
        sys.exit("melt rendered nothing: " + r.stderr[-800:])
    return os.path.join(out, frames[0])


def pixels(ffmpeg, png, w, h):
    raw = subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-vf", "scale=%d:%d:flags=area" % (w, h),
                          "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], check=True,
                         capture_output=True).stdout
    return raw


def at(raw, w, x, y):
    i = (y * w + x) * 3
    return tuple(raw[i:i + 3])


def is_red(rgb):
    return rgb[0] > 150 and rgb[1] < 90 and rgb[2] < 90


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    failures = 0

    def check(ok, what):
        nonlocal failures
        failures += not ok
        print("%s %s" % ("PASS" if ok else "FAIL", what))

    with tempfile.TemporaryDirectory() as tmp:
        W, H = 1920, 1080
        # Half way (frame 30 of a 60-frame reveal): drawn to x = 0.1 + 0.8 * 0.5 = 0.5.
        half = pixels(args.ffmpeg, render(args.melt, tmp, "half", 30), W, H)
        y = H // 2
        check(is_red(at(half, W, int(W * 0.12), y)), "start of the route is drawn at half time")
        check(is_red(at(half, W, int(W * 0.46), y)), "drawn up to just before the half way point")
        check(not is_red(at(half, W, int(W * 0.56), y)), "not drawn past the half way point (even speed)")
        full = pixels(args.ffmpeg, render(args.melt, tmp, "full", 75), W, H)
        check(is_red(at(full, W, int(W * 0.88), y)), "complete after the duration")
        check(not is_red(at(full, W, int(W * 0.5), int(H * 0.3))), "nothing drawn off the route")

        # Preview size versus export: the 960x540 render equals the 1080p one scaled down.
        small = pixels(args.ffmpeg, render(args.melt, tmp, "small", 30, size=(960, 540)), 480, 270)
        big = pixels(args.ffmpeg, render(args.melt, tmp, "big", 30), 480, 270)
        def red_area(raw):
            return sum(1 for i in range(0, len(raw), 3) if raw[i] > 110 and raw[i + 1] < 90)
        a, b = red_area(small), red_area(big)
        diff = sum(abs(p - q) for p, q in zip(small, big)) / len(big)
        check(b > 0 and abs(a - b) / b < 0.15 and diff < 4.0,
              "preview-size render matches the export (line area %d vs %d, mean diff %.2f)" % (a, b, diff))

        # Dashed: gaps along the route.
        dashed = pixels(args.ffmpeg, render(args.melt, tmp, "dashed", 75, style="dashed"), W, H)
        row = [is_red(at(dashed, W, x, y)) for x in range(int(W * 0.12), int(W * 0.88))]
        changes = sum(1 for a, b in zip(row, row[1:]) if a != b)
        check(changes >= 20 and any(row) and not all(row), "dashed line has dashes (%d edges)" % changes)

        # Arrow at the moving tip (green), pointing along the route.
        arrow = pixels(args.ffmpeg, render(args.melt, tmp, "arrow", 30, arrow=1), W, H)
        green = [x for x in range(int(W * 0.4), int(W * 0.6))
                 if (lambda p: p[1] > 150 and p[0] < 90)(at(arrow, W, x, y))]
        check(bool(green) and abs(max(green) - W * 0.5) < 8, "arrow tip at the end of the drawn part")
    print("%d failure(s)" % failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
