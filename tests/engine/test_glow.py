#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Glow (pattistudio_glow, Patti'studio MLT module) with the bundled melt.

- At strength 0 the picture is untouched (presets key the strength, and
  pattistudio:active limits the filter to those keys).
- On a game-like picture it looks like frei0r.glow at the same Blur (the
  presets switched service and kept their values).
- The glow round a small light is round (a Gaussian), not square like
  frei0r's box, and reaches about as far.
- A 9:16 picture with sizes that do not divide evenly renders too.

    python3 tests/engine/test_glow.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import os
import subprocess
import sys
import tempfile

W, H = 1920, 1080


def run(cmd):
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def pixels(ffmpeg, png):
    raw = subprocess.run([ffmpeg, "-v", "error", "-i", png, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         check=True, capture_output=True).stdout
    return raw


def render(melt, tmp, name, source, filt, width=W, height=H):
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w") as f:
        f.write(f"""<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="{width}" height="{height}" frame_rate_num="30" frame_rate_den="1" progressive="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="{width}" display_aspect_den="{height}" colorspace="709"/>
  <producer id="p"><property name="resource">{source}</property><property name="length">30</property>
    {filt}
  </producer>
  <playlist id="v1"><entry producer="p" in="0" out="29"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
""")
    out = os.path.join(tmp, name)
    os.makedirs(out, exist_ok=True)
    run([melt, "-silent", xml, "in=10", "out=10", "-consumer",
         "avformat:" + os.path.join(out, "%03d.png"), "vcodec=png", "pix_fmt=rgb24"])
    frames = sorted(os.listdir(out))
    if not frames:
        raise RuntimeError("no frame for " + name)
    return os.path.join(out, frames[0])


def glow(service, blur, strength=None):
    extra = "" if strength is None else f'<property name="strength">{strength}</property>'
    return (f'<filter><property name="mlt_service">{service}</property>'
            f'<property name="0">{blur}</property>{extra}</filter>')


def mean_abs(a, b):
    return sum(abs(x - y) for x, y in zip(a, b)) / len(a)


def luma(px, x, y, width=W):
    i = (y * width + x) * 3
    return 0.2126 * px[i] + 0.7152 * px[i + 1] + 0.0722 * px[i + 2]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    a = ap.parse_args()
    failures = []

    def check(ok, msg):
        print(("PASS " if ok else "FAIL ") + msg)
        if not ok:
            failures.append(msg)

    with tempfile.TemporaryDirectory(prefix="pattistudio-glow-") as tmp:
        # A game-like picture (bright sprites and text on a mid background)
        # and a small white light on near black.
        scene = os.path.join(tmp, "scene.png")
        run([a.ffmpeg, "-v", "error", "-f", "lavfi", "-i", f"testsrc2=s={W}x{H}:r=30", "-frames:v", "1", scene])
        dot = os.path.join(tmp, "dot.png")
        run([a.ffmpeg, "-v", "error", "-f", "lavfi", "-i", f"color=c=0x080808:s={W}x{H}", "-vf",
             f"drawbox=x={W // 2 - 6}:y={H // 2 - 6}:w=12:h=12:color=white:t=fill", "-frames:v", "1", dot])

        plain = pixels(a.ffmpeg, render(a.melt, tmp, "plain", scene, ""))
        off = pixels(a.ffmpeg, render(a.melt, tmp, "off", scene, glow("pattistudio_glow", 0.3, 0)))
        check(mean_abs(plain, off) < 0.01 and max(abs(x - y) for x, y in zip(plain, off)) <= 1,
              "strength 0 leaves the picture untouched (mean diff %.3f)" % mean_abs(plain, off))

        for blur in (0.2, 0.3, 0.45):
            ref = pixels(a.ffmpeg, render(a.melt, tmp, "f0r%s" % blur, scene, glow("frei0r.glow", blur)))
            new = pixels(a.ffmpeg, render(a.melt, tmp, "pg%s" % blur, scene, glow("pattistudio_glow", blur)))
            d = mean_abs(ref, new)
            brighter = mean_abs(plain, new)
            check(d < 4.0 and brighter > 2.0,
                  "Blur %.2f looks like frei0r.glow (mean diff %.2f, glow adds %.2f)" % (blur, d, brighter))

        half = pixels(a.ffmpeg, render(a.melt, tmp, "half", scene, glow("pattistudio_glow", 0.3, 0.5)))
        full = pixels(a.ffmpeg, render(a.melt, tmp, "full", scene, glow("pattistudio_glow", 0.3)))
        dh, df = mean_abs(plain, half), mean_abs(plain, full)
        check(0.35 * df < dh < 0.65 * df, "strength 0.5 lays on about half the glow (%.2f of %.2f)" % (dh, df))

        # Round, not square: at the same distance from the light, along the
        # axis and along the diagonal, the glow is about as bright. frei0r's
        # box at Blur 0.3 reaches 14 px; the Gaussian has the same spread.
        lit = pixels(a.ffmpeg, render(a.melt, tmp, "dot", dot, glow("pattistudio_glow", 0.3)))
        # The background screened over itself is a little brighter too:
        # measure the glow from the lit background far from the light.
        base = luma(lit, 10, 10)
        cx, cy, r = W // 2, H // 2, 20
        axis = luma(lit, cx + r, cy) - base
        diag = luma(lit, cx + int(r / 2 ** 0.5), cy + int(r / 2 ** 0.5)) - base
        far = luma(lit, cx + 120, cy) - base
        check(axis > 3.0 and abs(axis - diag) < 0.35 * axis,
              "the glow round a light is round (axis %.1f, diagonal %.1f)" % (axis, diag))
        check(far < 1.0, "the glow fades out away from the light (%.1f at 120 px)" % far)

        # Portrait, sizes that do not divide by the reduction.
        try:
            tall = render(a.melt, tmp, "tall", scene, glow("pattistudio_glow", 0.45), 1078, 1918)
            px = pixels(a.ffmpeg, tall)
            check(len(px) == 1078 * 1918 * 3, "9:16 1078x1918 renders")
        except (subprocess.CalledProcessError, RuntimeError) as e:
            check(False, "9:16 1078x1918 renders (%s)" % e)

    if failures:
        print("%d failure(s)" % len(failures))
        return 1
    print("all glow checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
