#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Track compositing: a smaller picture on V2 shows V1 around it.

Patti'studio composites V1 over the background (so V1 clip opacity works).
Every track above must then composite over the background too
(MultitrackModel::compositeOnBackground): stacked on V1 instead, V2 was
drawn over black and hid the video (owner report 2026-12-17, a logo PNG
scaled down on V2 turned the whole picture black).

V1 is red, V2 a green picture scaled to the middle with the
Size, Position & Rotate filter. Outside it V1 must show, inside it V2.
The old layout (V2 over V1) is rendered too and must show the bug, so the
test proves it would catch a regression.

    xvfb-run -a python3 tests/engine/test_track_composite.py --melt melt
"""

import argparse
import os
import subprocess
import sys
import tempfile

XML = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="640" height="360" frame_rate_num="25" frame_rate_den="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" progressive="1" colorspace="709"/>
  <producer id="black"><property name="resource">#ff000000</property><property name="mlt_service">color</property><property name="length">25</property></producer>
  <producer id="footage"><property name="resource">#ffff0000</property><property name="mlt_service">color</property><property name="length">25</property></producer>
  <producer id="logo"><property name="resource">#ff00ff00</property><property name="mlt_service">color</property><property name="length">25</property>
    <filter><property name="background">color:#00000000</property><property name="mlt_service">affine</property><property name="shotcut:filter">affineSizePosition</property><property name="transition.fill">1</property><property name="transition.distort">0</property><property name="transition.rect">211 120 166 94 1</property><property name="transition.valign">middle</property><property name="transition.halign">center</property><property name="transition.b_alpha">0</property></filter>
  </producer>
  <playlist id="background"><entry producer="black" in="0" out="9"/></playlist>
  <playlist id="v1"><entry producer="footage" in="0" out="9"/></playlist>
  <playlist id="v2"><entry producer="logo" in="0" out="9"/></playlist>
  <tractor id="t">
    <track producer="background"/>
    <track producer="v1"/>
    <track producer="v2"/>
    <transition><property name="a_track">0</property><property name="b_track">1</property><property name="mlt_service">qtblend</property><property name="compositing">0</property><property name="distort">0</property></transition>
    <transition><property name="a_track">{a_track}</property><property name="b_track">2</property><property name="mlt_service">qtblend</property><property name="compositing">0</property><property name="distort">0</property></transition>
  </tractor>
</mlt>
"""


def render(melt, tmp, a_track):
    xml = os.path.join(tmp, "a%d.mlt" % a_track)
    with open(xml, "w") as f:
        f.write(XML.format(a_track=a_track))
    out = os.path.join(tmp, "a%d" % a_track)
    os.makedirs(out, exist_ok=True)
    subprocess.run([melt, "-silent", xml, "in=0", "out=0", "-consumer",
                    "avformat:" + os.path.join(out, "%03d.png"), "vcodec=png"],
                   capture_output=True, text=True, timeout=120)
    frames = sorted(os.listdir(out))
    if not frames:
        sys.exit("melt rendered nothing")
    return os.path.join(out, frames[0])


def pixel(ffmpeg, png, x, y):
    raw = subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-vf", f"crop=1:1:{x}:{y}",
                          "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], check=True,
                         capture_output=True).stdout
    return tuple(raw[:3])


def near(rgb, want):
    return all(abs(a - b) <= 24 for a, b in zip(rgb, want))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    red, green = (255, 0, 0), (0, 255, 0)
    failures = 0
    with tempfile.TemporaryDirectory() as tmp:
        fixed = render(args.melt, tmp, 0)
        for name, xy, want in (("outside the picture", (20, 20), red),
                               ("inside the picture", (294, 167), green)):
            got = pixel(args.ffmpeg, fixed, *xy)
            ok = near(got, want)
            failures += not ok
            print("%s [%s] %s (want %s)" % ("PASS" if ok else "FAIL", name, got, want))
        old = pixel(args.ffmpeg, render(args.melt, tmp, 1), 20, 20)
        caught = not near(old, red)
        failures += not caught
        print("%s [old layout shows the bug] %s" % ("PASS" if caught else "FAIL", old))
    print("%d failure(s)" % failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
