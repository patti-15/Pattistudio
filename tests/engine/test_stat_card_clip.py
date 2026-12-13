#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A layer clipped to a stat card shows only inside the card's panel.

This is what Alt+click on a track header builds (TimelineDock::
toggleClipToLayerBelow): V1 is other footage (blue), V2 the clipped layer
(red) with a "shape" track filter that uses the card's panel mask, and V3 the
card without its panel fill (a white square stands in for its text and bars).
Tracks are composited like the timeline does (qtblend). Outside the panel V1
must show, inside it V2, and the card content stays on top.

    python3 tests/engine/test_stat_card_clip.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import os
import subprocess
import sys
import struct
import tempfile
import zlib

XML = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="640" height="360" frame_rate_num="25" frame_rate_den="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" progressive="1" colorspace="709"/>
  <producer id="footage"><property name="resource">#ff0000ff</property><property name="mlt_service">color</property><property name="length">25</property></producer>
  <producer id="layer"><property name="resource">#ffff0000</property><property name="mlt_service">color</property><property name="length">25</property></producer>
  <producer id="card"><property name="resource">{card}</property><property name="mlt_service">qimage</property><property name="length">25</property></producer>
  <playlist id="v1"><entry producer="footage" in="0" out="9"/></playlist>
  <playlist id="v2"><entry producer="layer" in="0" out="9"/>
    <filter><property name="mlt_service">shape</property><property name="resource">{mask}</property><property name="use_luminance">0</property><property name="use_mix">0</property><property name="mix">100</property><property name="softness">0</property><property name="invert">0</property><property name="audio_match">0</property><property name="alpha_operation">overwrite</property><property name="pattistudio:statcardmask">1</property></filter>
  </playlist>
  <playlist id="v3"><entry producer="card" in="0" out="9"/></playlist>
  <tractor id="t">
    <track producer="v1"/>
    <track producer="v2"/>
    <track producer="v3"/>
    <transition><property name="mlt_service">qtblend</property><property name="a_track">0</property><property name="b_track">1</property></transition>
    <transition><property name="mlt_service">qtblend</property><property name="a_track">0</property><property name="b_track">2</property></transition>
  </tractor>
</mlt>
"""


def write_png(path, width, height, box):
    """An RGBA PNG, fully transparent except an opaque white box (x, y, w, h).

    Written by hand: ffmpeg's drawbox paints the color but leaves the alpha
    channel at 0, which made the whole picture transparent.
    """
    bx, by, bw, bh = box
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            inside = bx <= x < bx + bw and by <= y < by + bh
            rows += b"\xff\xff\xff\xff" if inside else b"\x00\x00\x00\x00"

    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(rows), 6)))
        f.write(chunk(b"IEND", b""))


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
    tmp = tempfile.mkdtemp(prefix="pattistudio-statcard-")
    mask = os.path.join(tmp, "mask.png")
    card = os.path.join(tmp, "card.png")
    # The panel: x 200..440, y 60..300. The card content: a white square in it.
    write_png(mask, 640, 360, (200, 60, 240, 240))
    write_png(card, 640, 360, (300, 160, 40, 40))
    xml = os.path.join(tmp, "clip.mlt")
    with open(xml, "w") as f:
        f.write(XML.format(mask=mask.replace("\\", "/"), card=card.replace("\\", "/")))
    seq = os.path.join(tmp, "out")
    os.makedirs(seq, exist_ok=True)
    r = subprocess.run([args.melt, "-silent", xml, "in=0", "out=2", "-consumer",
                        "avformat:" + os.path.join(seq, "%03d.png"), "vcodec=png"],
                       capture_output=True, text=True, timeout=180)
    frames = sorted(os.listdir(seq))
    if not frames:
        print(f"FAIL no frame rendered: {r.stderr[-300:]}")
        return 1
    png = os.path.join(seq, frames[-1])
    checks = [("outside the panel", (40, 40), "blue"),
              ("inside the panel", (220, 80), "red"),
              ("card content", (320, 180), "white")]
    failures = 0
    for name, (x, y), want in checks:
        r_, g, b = pixel(args.ffmpeg, png, x, y)
        ok = {"blue": b > 150 and r_ < 100 and g < 100,
              "red": r_ > 150 and g < 100 and b < 100,
              "white": r_ > 200 and g > 200 and b > 200}[want]
        print(("PASS" if ok else "FAIL") + f" [{name}] {(r_, g, b)} (want {want})")
        failures += 0 if ok else 1
    print(f"{3 - failures}/3 stat card clip checks passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
