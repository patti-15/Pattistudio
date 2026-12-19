#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Gaming Toolkit Cheap / Mid / Expensive: the info card part with the
bundled melt (the filters app/src/gamingtemplatebuilder.cpp writes).

- The card (pattistudio_card) draws its header band in the category color
  and its body in the card color, inside its rectangle only.
- The intro / outro Motion (qtblend keys, "slide"): nothing on the first
  frame, the card in place after the intro, gone again on the last frame.
- A preview-sized render matches the 1080p export scaled down.

    xvfb-run -a python3 tests/engine/test_tiers.py --melt melt
"""

import argparse
import os
import subprocess
import sys
import tempfile

XML = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="{w}" height="{h}" frame_rate_num="30" frame_rate_den="1" progressive="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" colorspace="709"/>
  <producer id="bg"><property name="resource">#ff0000ff</property><property name="mlt_service">color</property><property name="length">60</property></producer>
  <producer id="card"><property name="resource">#00000000</property><property name="mlt_service">color</property><property name="length">60</property><property name="mlt_image_format">rgba</property>
    <filter in="0" out="59">
      <property name="mlt_service">pattistudio_card</property>
      <property name="rect">0.3 0.2 0.4 0.6</property>
      <property name="color">#ff202020</property>
      <property name="opacity">1</property>
      <property name="border_color">#ff00ff00</property>
      <property name="border_width">4</property>
      <property name="radius">18</property>
      <property name="shadow">0</property>
      <property name="header_color">#ff00ff00</property>
      <property name="header_height">0.2</property>
    </filter>
    <filter in="0" out="59">
      <property name="mlt_service">qtblend</property>
      <property name="rect">{motion}</property>
      <property name="compositing">0</property>
      <property name="distort">0</property>
    </filter>
  </producer>
  <playlist id="v1"><entry producer="bg" in="0" out="59"/></playlist>
  <playlist id="v2"><entry producer="card" in="0" out="59"/></playlist>
  <tractor id="t">
    <track producer="v1"/><track producer="v2"/>
    <transition><property name="mlt_service">qtblend</property><property name="a_track">0</property><property name="b_track">1</property></transition>
  </tractor>
</mlt>
"""


def motion(w, h):
    """Builder::attachMotion for slide in 15 frames, fade out 12 frames, 60 frames."""
    def rect(dy, opacity):
        return "%.1f %.1f %.1f %.1f %.3f" % (0, dy * h, w, h, opacity)
    still = rect(0, 1)
    return "0~=%s;15=%s;47~=%s;59=%s" % (rect(0.08, 0), still, still, rect(0, 0))


W, H = 192, 108


def render(melt, tmp, name, frame, size=(1920, 1080)):
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w") as f:
        f.write(XML.format(w=size[0], h=size[1], motion=motion(*size)))
    out = os.path.join(tmp, name)
    os.makedirs(out, exist_ok=True)
    subprocess.run([melt, "-silent", xml, "in=%d" % frame, "out=%d" % frame, "-consumer",
                    "avformat:" + os.path.join(out, "%03d.png"), "vcodec=png", "pix_fmt=rgb24"],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    files = sorted(os.listdir(out))
    if not files:
        raise RuntimeError("melt wrote nothing for " + name)
    return os.path.join(out, files[0])


def pixels(ffmpeg, png):
    return subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-vf", "scale=%d:%d:flags=area" % (W, H),
                           "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], check=True,
                          stdout=subprocess.PIPE).stdout


def px(raw, x, y):
    i = (y * W + x) * 3
    return raw[i], raw[i + 1], raw[i + 2]


def is_blue(p):
    return p[2] > 200 and p[0] < 40 and p[1] < 40


def is_green(p):
    return p[1] > 200 and p[0] < 60 and p[2] < 60


def is_card(p):
    return all(25 < c < 45 for c in p)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    failures = []

    def check(ok, what):
        print(("PASS " if ok else "FAIL ") + what)
        if not ok:
            failures.append(what)

    with tempfile.TemporaryDirectory() as tmp:
        first = pixels(args.ffmpeg, render(args.melt, tmp, "first", 0))
        check(is_blue(px(first, 96, 54)) and is_blue(px(first, 96, 30)), "nothing shows on the first frame")
        mid = pixels(args.ffmpeg, render(args.melt, tmp, "mid", 30))
        # Card 0.3..0.7 x 0.2..0.8; header 0.2..0.32.
        check(is_green(px(mid, 96, 28)), "header in the category color %s" % (px(mid, 96, 28),))
        check(is_card(px(mid, 96, 60)), "card body in the card color %s" % (px(mid, 96, 60),))
        check(is_blue(px(mid, 40, 54)) and is_blue(px(mid, 150, 54)), "nothing outside the card")
        late = pixels(args.ffmpeg, render(args.melt, tmp, "late", 59))
        check(is_blue(px(late, 96, 60)), "gone after the outro")
        small = pixels(args.ffmpeg, render(args.melt, tmp, "small", 30, size=(960, 540)))
        d = sum(abs(a - b) for a, b in zip(mid, small)) / len(mid)
        check(d < 4, "preview size matches the export (mean diff %.2f)" % d)
    if failures:
        print("%d failure(s)" % len(failures))
        return 1
    print("all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
