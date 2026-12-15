#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Chroma key effects key out a green screen on V2 so V1 shows through.

V1 is solid blue; V2 is a green screen with a red square. Each chroma key
effect is attached to V2 with the defaults its panel sets; the tracks are
composited like the timeline does (qtblend). The green area must turn blue
and the red square must stay red.

    python3 tests/engine/test_chroma_key.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import os
import subprocess
import sys
import tempfile

KEYS = {
    "Chroma Key: Simple": '<filter mlt_service="frei0r.bluescreen0r"><property name="mlt_service">frei0r.bluescreen0r</property><property name="0">#00ef00</property><property name="1">0.288</property><property name="threads">0</property></filter>',
    "Chroma Key: Advanced": '<filter><property name="mlt_service">frei0r.select0r</property><property name="0">#00cc00</property><property name="1">1</property><property name="2">0.2</property><property name="3">0.2</property><property name="4">0.2</property><property name="5">0</property><property name="6">0</property><property name="7">0.5</property><property name="8">0.9</property><property name="9">0.5</property><property name="threads">0</property></filter>',
}

# Green Screen Removal uses select0r in Minimum mode, one mask per sampled color.
KEYS["Green Screen Removal"] = KEYS["Chroma Key: Advanced"] + KEYS["Chroma Key: Advanced"].replace(
    "#00cc00", "#ffff00")

XML = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="640" height="360" frame_rate_num="25" frame_rate_den="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" progressive="1" colorspace="709"/>
  <producer id="bg"><property name="resource">#ff0000ff</property><property name="mlt_service">color</property><property name="length">25</property></producer>
  <producer id="fg"><property name="resource">{fg}</property><property name="length">25</property>{key}</producer>
  <playlist id="v1"><entry producer="bg" in="0" out="9"/></playlist>
  <playlist id="v2"><entry producer="fg" in="0" out="9"/></playlist>
  <tractor id="t">
    <track producer="v1"/>
    <track producer="v2"/>
    <transition><property name="mlt_service">qtblend</property><property name="a_track">0</property><property name="b_track">1</property></transition>
  </tractor>
</mlt>
"""


def pixel(ffmpeg, png, x, y):
    raw = subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-vf", f"crop=1:1:{x}:{y}",
                          "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], check=True,
                         capture_output=True).stdout
    return tuple(raw[:3])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pattistudio-chroma-")
    fg = os.path.join(tmp, "greenscreen.png")
    subprocess.run([args.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "color=c=0x00ef00:s=640x360,drawbox=x=100:y=100:w=80:h=80:c=yellow:t=fill,drawbox=x=270:y=130:w=100:h=100:c=red:t=fill",
                    "-frames:v", "1", fg], check=True)
    failures = 0
    for name, key in KEYS.items():
        xml = os.path.join(tmp, name.replace(":", "").replace(" ", "_") + ".mlt")
        with open(xml, "w") as f:
            f.write(XML.format(fg=fg.replace("\\", "/"), key=key))
        seq = xml[:-4]
        os.makedirs(seq, exist_ok=True)
        r = subprocess.run([args.melt, "-silent", xml, "in=0", "out=3", "-consumer",
                            "avformat:" + os.path.join(seq, "%03d.png"), "vcodec=png"],
                           capture_output=True, text=True, timeout=180)
        frames = sorted(os.listdir(seq))
        if not frames:
            print(f"FAIL [{name}] no frame rendered: {r.stderr[-300:]}")
            failures += 1
            continue
        png = os.path.join(seq, frames[-1])
        green_area = pixel(args.ffmpeg, png, 40, 40)
        square = pixel(args.ffmpeg, png, 320, 180)
        keyed = green_area[2] > 150 and green_area[1] < 100
        if name == "Green Screen Removal":
            second = pixel(args.ffmpeg, png, 140, 140)
            keyed = keyed and second[2] > 150 and second[1] < 100
            print(f"Second sampled color {second} (want blue)")
        kept = square[0] > 150 and square[1] < 100 and square[2] < 100
        print(("PASS" if keyed and kept else "FAIL")
              + f" [{name}] green area {green_area} (want blue), red square {square} (want red)")
        failures += 0 if keyed and kept else 1
    print(f"{failures} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
