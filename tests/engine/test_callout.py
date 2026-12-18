#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Gaming Toolkit: Callout (pattistudio_callout) with the bundled melt.

- Order: the target appears first, then the line, then the box, then the
  text; at the end the exit plays and nothing is left on the last frame.
- Manual tracking: with keyframes on the target, the anchor follows them
  (interpolated between keys) while the box stays put.
- A preview-sized render matches the 1080p export scaled down.

    xvfb-run -a python3 tests/engine/test_callout.py --melt melt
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
    <filter in="0" out="89">
      <property name="mlt_service">pattistudio_callout</property>
      <property name="anchor_x">{anchor_x}</property>
      <property name="anchor_y">0.7</property>
      <property name="box_x">0.6</property>
      <property name="box_y">0.15</property>
      <property name="text">Boss spawns here</property>
      <property name="anchor_style">circle</property>
      <property name="anchor_color">#ff00ff00</property>
      <property name="anchor_glow">0</property>
      <property name="anchor_outline">0</property>
      <property name="anchor_size">40</property>
      <property name="line_color">#ffff0000</property>
      <property name="line_glow">0</property>
      <property name="line_style">straight</property>
      <property name="bg_color">#ff0000ff</property>
      <property name="bg_opacity">1</property>
      <property name="border_width">0</property>
      <property name="shadow">0</property>
      <property name="out_duration">0.6</property>
    </filter>
  </producer>
  <playlist id="v1"><entry producer="bg" in="0" out="89"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
"""


def render(melt, tmp, name, frame, size=None, anchor_x="0.3"):
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w") as f:
        f.write(XML.format(anchor_x=anchor_x))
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
    return subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-vf", "scale=%d:%d:flags=area" % (w, h),
                           "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], check=True,
                          capture_output=True).stdout


def at(raw, w, x, y):
    i = (y * w + x) * 3
    return tuple(raw[i:i + 3])


def count(raw, test):
    return sum(1 for i in range(0, len(raw), 3) if test(raw[i], raw[i + 1], raw[i + 2]))


def green(r, g, b):
    return g > 150 and r < 90 and b < 90


def red(r, g, b):
    return r > 150 and g < 90 and b < 90


def blue(r, g, b):
    return b > 150 and r < 90 and g < 90


def white(r, g, b):
    return r > 200 and g > 200 and b > 200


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

    W, H = 480, 270
    with tempfile.TemporaryDirectory() as tmp:
        f4 = pixels(args.ffmpeg, render(args.melt, tmp, "f4", 4), W, H)
        check(count(f4, green) > 0 and count(f4, blue) == 0 and count(f4, red) == 0,
              "first the target only")
        f12 = pixels(args.ffmpeg, render(args.melt, tmp, "f12", 12), W, H)
        check(count(f12, red) > 0 and count(f12, blue) == 0, "then the line, before the box")
        f40 = pixels(args.ffmpeg, render(args.melt, tmp, "f40", 40), W, H)
        check(count(f40, blue) > 200 and count(f40, white) > 20, "box with its text")
        last = pixels(args.ffmpeg, render(args.melt, tmp, "last", 89), W, H)
        check(count(last, green) + count(last, red) + count(last, blue) + count(last, white) == 0,
              "exit animation leaves nothing on the last frame")

        # Tracking: anchor keyed from x 0.2 (frame 0) to 0.5 (frame 60).
        keys = "00:00:00.000=0.2;00:00:02.000=0.5"
        mid = pixels(args.ffmpeg, render(args.melt, tmp, "track", 30, anchor_x=keys), W, H)
        xs = [x for x in range(W) for y in range(int(H * 0.6), int(H * 0.8)) if green(*at(mid, W, x, y))]
        centre = (min(xs) + max(xs)) / 2 / W if xs else -1
        check(abs(centre - 0.35) < 0.02, "target follows its keyframes (x %.3f, want 0.35)" % centre)
        check(count(mid, blue) > 200, "box stays while the target moves")

        small = pixels(args.ffmpeg, render(args.melt, tmp, "small", 40, size=(960, 540)), W, H)
        a, b = count(small, blue), count(f40, blue)
        check(b > 0 and abs(a - b) / b < 0.1, "preview-size render matches the export (box %d vs %d)" % (a, b))
    print("%d failure(s)" % failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
