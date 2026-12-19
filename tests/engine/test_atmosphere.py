#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Atmosphere filters (Patti'studio MLT module) with the bundled melt.

pattistudio_fogdrift, _particles, _colorlight, _sidefade and _runecircle:

- each one changes the picture, and does nothing at amount / opacity 0;
- a frame always looks the same (scrubbing and export agree);
- Side Fade darkens the chosen side and leaves the other untouched;
- Color Light adds its colour around its centre, not far from it;
- Rune Circle draws its ring at the given size, and Tilt flattens it;
- Particles and Rune Circle add light on a transparent clip too (alpha);
- Fog Drift is smooth: no square blocks from the noise grid;
- each filter keeps to a time budget at 1080p (generous, for slow runners).

    python3 tests/engine/test_atmosphere.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import os
import subprocess
import sys
import tempfile
import time

W, H = 1920, 1080


def run(cmd):
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def pixels(ffmpeg, png, fmt="rgb24"):
    return subprocess.run([ffmpeg, "-v", "error", "-i", png, "-f", "rawvideo", "-pix_fmt", fmt, "-"],
                          check=True, capture_output=True).stdout


def filt(service, **props):
    body = "".join(f'<property name="{k}">{v}</property>' for k, v in props.items())
    return f'<filter><property name="mlt_service">{service}</property>{body}</filter>'


def doc(tmp, name, producer, filters, width=W, height=H):
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w") as f:
        f.write(f"""<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  <profile width="{width}" height="{height}" frame_rate_num="30" frame_rate_den="1" progressive="1" sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="{width}" display_aspect_den="{height}" colorspace="709"/>
  <producer id="p">{producer}<property name="length">90</property>{filters}</producer>
  <playlist id="v1"><entry producer="p" in="0" out="89"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
""")
    return xml


def render(melt, tmp, name, producer, filters, frame=20, width=W, height=H, fmt="rgb24"):
    xml = doc(tmp, name, producer, filters, width, height)
    out = os.path.join(tmp, name)
    os.makedirs(out, exist_ok=True)
    run([melt, "-silent", xml, f"in={frame}", f"out={frame}", "-consumer",
         "avformat:" + os.path.join(out, "%03d.png"), "vcodec=png", "pix_fmt=" + fmt])
    frames = sorted(os.listdir(out))
    if not frames:
        raise RuntimeError("no frame for " + name)
    return os.path.join(out, frames[0])


def timed(melt, tmp, name, producer, filters, frames=30):
    """Milliseconds a frame to render `frames` frames to raw RGBA (no encoder)."""
    xml = doc(tmp, name, producer, filters)
    t0 = time.time()
    run([melt, "-silent", xml, "in=0", f"out={frames - 1}", "-consumer", "avformat:" + os.devnull,
         "f=rawvideo", "vcodec=rawvideo", "pix_fmt=rgba", "an=1", "real_time=0", "threads=1"])
    return (time.time() - t0) / frames * 1000


def mean_abs(a, b):
    return sum(abs(x - y) for x, y in zip(a[::7], b[::7])) / len(a[::7])


def region(px, x0, y0, x1, y1, width=W, ch=None):
    total, n = 0.0, 0
    for y in range(y0, y1, 4):
        for x in range(x0, x1, 4):
            i = (y * width + x) * 3
            total += (0.2126 * px[i] + 0.7152 * px[i + 1] + 0.0722 * px[i + 2]) if ch is None else px[i + ch]
            n += 1
    return total / n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    a = ap.parse_args()
    failures = []

    def check(ok, message):
        print(("ok   " if ok else "FAIL ") + message)
        if not ok:
            failures.append(message)

    with tempfile.TemporaryDirectory() as tmp:
        # A busy, mid-grey test picture: moving test pattern.
        video = os.path.join(tmp, "src.mp4")
        run([a.ffmpeg, "-v", "error", "-y", "-f", "lavfi", "-i", f"testsrc2=size={W}x{H}:rate=30", "-t", "3",
             "-pix_fmt", "yuv420p", video])
        src = f'<property name="resource">{video}</property>'
        dark = '<property name="mlt_service">color</property><property name="resource">#ff101418</property>'
        clear = '<property name="mlt_service">color</property><property name="resource">#00000000</property>'
        base = pixels(a.ffmpeg, render(a.melt, tmp, "base", src, ""))
        dark_base = pixels(a.ffmpeg, render(a.melt, tmp, "dark", dark, ""))

        cases = {
            "fogdrift": (filt("pattistudio_fogdrift", amount=0.8, top=0), filt("pattistudio_fogdrift", amount=0)),
            "particles": (filt("pattistudio_particles", count=300, size=6),
                          filt("pattistudio_particles", count=300, size=6, opacity=0)),
            "colorlight": (filt("pattistudio_colorlight", intensity=0.8),
                           filt("pattistudio_colorlight", intensity=0)),
            "sidefade": (filt("pattistudio_sidefade"), filt("pattistudio_sidefade", darkness=0, desaturate=0)),
            "runecircle": (filt("pattistudio_runecircle", opacity=1), filt("pattistudio_runecircle", opacity=0)),
        }
        for name, (on, off) in cases.items():
            p_on = pixels(a.ffmpeg, render(a.melt, tmp, name + "_on", dark, on))
            p_off = pixels(a.ffmpeg, render(a.melt, tmp, name + "_off", dark, off))
            p_again = pixels(a.ffmpeg, render(a.melt, tmp, name + "_again", dark, on))
            d_on, d_off = mean_abs(p_on, dark_base), mean_abs(p_off, dark_base)
            check(d_on > 1.0, f"{name}: changes the picture (mean diff {d_on:.2f})")
            check(d_off < 0.05, f"{name}: off at 0 (mean diff {d_off:.3f})")
            check(p_on == p_again, f"{name}: the same frame renders the same")

        # Side Fade: dark on the left, untouched on the right.
        sf = pixels(a.ffmpeg, render(a.melt, tmp, "sf", src, filt("pattistudio_sidefade", darkness=1, start=0.1,
                                                                     end=0.5, desaturate=0)))
        left, right = region(sf, 0, 0, 150, H), region(sf, 1100, 0, W, H)
        left0, right0 = region(base, 0, 0, 150, H), region(base, 1100, 0, W, H)
        check(left < 12 and left0 > 40, f"sidefade: left side dark ({left0:.0f} -> {left:.0f})")
        check(abs(right - right0) < 0.6, f"sidefade: right side untouched ({right0:.1f} -> {right:.1f})")
        sf2 = pixels(a.ffmpeg, render(a.melt, tmp, "sf2", src, filt("pattistudio_sidefade", darkness=1, angle=180,
                                                                       start=0.1, end=0.5, desaturate=0)))
        check(region(sf2, W - 150, 0, W, H) < 12, "sidefade: angle 180 darkens the right side")

        # Color Light: blue light at the left third, nothing far from it.
        cl = pixels(a.ffmpeg, render(a.melt, tmp, "cl", dark, filt("pattistudio_colorlight", x=0.25, y=0.5,
                                                                       radius_x=0.2, radius_y=0.3, intensity=1,
                                                                       color="#ff2060ff")))
        b_mid, b_far = region(cl, 440, 500, 520, 580, ch=2), region(cl, 1500, 100, 1800, 300, ch=2)
        b_dark = region(dark_base, 440, 500, 520, 580, ch=2)
        check(b_mid > b_dark + 120, f"colorlight: blue near its centre ({b_dark:.0f} -> {b_mid:.0f})")
        # Up to one level of drift is the YUV <-> RGBA round trip some builds round differently.
        check(abs(b_far - b_dark) <= 1.5, f"colorlight: nothing far away ({b_dark:.1f} -> {b_far:.1f})")

        # Rune Circle: outer ring at the given size; tilt makes it flat.
        rc = pixels(a.ffmpeg, render(a.melt, tmp, "rc", dark, filt("pattistudio_runecircle", size=0.8, glow=0,
                                                                       opacity=1, speed=0)))
        ring_y = int(H / 2 - 0.98 * 0.8 * H / 2)
        on_ring = region(rc, W // 2 - 20, ring_y - 3, W // 2 + 20, ring_y + 4)
        above = region(rc, W // 2 - 20, ring_y - 40, W // 2 + 20, ring_y - 20)
        check(on_ring > above + 30, f"runecircle: ring drawn at its size ({above:.0f} vs {on_ring:.0f})")
        rt = pixels(a.ffmpeg, render(a.melt, tmp, "rt", dark, filt("pattistudio_runecircle", size=0.8, glow=0,
                                                                       opacity=1, speed=0, tilt=60)))
        check(region(rt, W // 2 - 20, ring_y - 3, W // 2 + 20, ring_y + 4) < on_ring - 30,
              "runecircle: tilt flattens the circle")

        # Light on a transparent clip: alpha rises where particles / runes are.
        for name, f in (("particles", filt("pattistudio_particles", count=400, size=8)),
                        ("runecircle", filt("pattistudio_runecircle", opacity=1))):
            px = pixels(a.ffmpeg, render(a.melt, tmp, name + "_alpha", clear, f, fmt="rgba"), "rgba")
            alpha = px[3::4]
            covered = sum(1 for v in alpha[::13] if v > 8) / len(alpha[::13])
            check(0.002 < covered < 0.9, f"{name}: adds light on a transparent clip ({covered:.3f} covered)")

        # Fog Drift is smooth: neighbouring pixels never jump (no square blocks).
        # A mid grey keeps the brightest billows below white, so a clipped edge
        # does not count as a jump.
        fog = pixels(a.ffmpeg, render(a.melt, tmp, "fog", dark, filt("pattistudio_fogdrift", amount=1, top=0,
                                                                        contrast=1, color="#ff808080",
                                                                        color2="#ff808080")))
        jump = 0
        for y in range(0, H, 9):
            row = y * W * 3
            for x in range(0, W - 1):
                d = abs(fog[row + x * 3 + 1] - fog[row + x * 3 + 4])
                jump = max(jump, d)
        check(jump <= 12, f"fogdrift: smooth (largest step between neighbours {jump})")

        # Time budget at 1080p, net of decoding the clip.
        t0 = timed(a.melt, tmp, "t_base", src, filt("pattistudio_sidefade", darkness=0, desaturate=0))
        for name, (on, _) in cases.items():
            t = timed(a.melt, tmp, "t_" + name, src, on) - t0
            check(t < 120, f"{name}: {t:.1f} ms a frame at 1080p (budget 120)")

    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
