#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Render Patti'studio's one-click motion effects with the bundled melt.

The keyframe strings below exercise the curves from pattistudio_motion/
PresetUi.qml with fixed frame counts (12 frames for the blur tests).
Each check renders one frame with and without the effect and compares them.

    python3 tests/engine/test_motion_presets.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "scripts", "elements"))
from make_looks import motion_blur_keys

W, H = 480, 270


def rect(zoom, dx=0.0, dy=0.0):
    # As PresetUi.qml writes it: the opacity is required by qtblend.
    w = 100 * zoom
    x = -(w - 100) / 2 + dx
    return f"{x:.2f}% {x + dy - dx:.2f}% {w:.2f}% {w:.2f}% 1"


AFFINE = {"transition.fill": "1", "transition.distort": "0", "transition.valign": "middle",
          "transition.halign": "center", "background": "color:#00000000"}


def blur(outgoing):
    return motion_blur_keys(0.45, 12 if outgoing else 0, 12, outgoing)


CASES = [
    # name, service, props, frame, expectation
    ("Punch zoom, first frame untouched", "qtblend",
     {"rect": f"0h={rect(1)};12={rect(1.175)}"}, 0, "same"),
    ("Punch zoom, zoomed after 12 frames", "qtblend",
     {"rect": f"0h={rect(1)};12={rect(1.175)}"}, 20, "changed"),
    ("Pulse zoom, peak", "qtblend",
     {"rect": f"0e={rect(1)};4b={rect(1.125)};12={rect(1)}"}, 4, "changed"),
    ("Camera shake", "qtblend",
     {"rect": ";".join(f"{f}={rect(1.04, 2 * (-1) ** f, 2 * (-1) ** (f // 2))}"
                        for f in range(0, 50, 2))}, 10, "changed"),
    ("Cinematic bars after the slide-in", "qtcrop",
     {"rect": "0h=0 0 1920 1080;20=0 154 1920 772", "color": "#ff000000", "radius": "0"}, 24, "changed"),
    ("Swing tilt", "affine",
     {**AFFINE, "transition.rect": rect(1.06), "transition.fix_rotate_x": "0c=2;12c=-2;24c=2;36c=-2"}, 12, "changed"),
    ("Spin in, rotated first frame", "affine",
     {**AFFINE, "transition.rect": f"0h={rect(0.75)};12={rect(1)}", "transition.fix_rotate_x": "0h=-90;12=0"}, 0, "changed"),
    ("White flash in, bright first frame", "brightness", {"level": "0e=3.00;12=1"}, 0, "brighter"),
    ("White flash in, normal after", "brightness", {"level": "0e=3.00;12=1"}, 20, "same"),
    ("Blur in, blurred first frame", "frei0r.IIRblur", {"1": "0.99", "0": "0e=0.450;12=0"}, 0, "changed"),
    ("Blur in, sharp after", "frei0r.IIRblur", {"1": "0.99", "0": "0e=0.450;12=0"}, 20, "same"),
    ("Gaussian in, blurred start", "avfilter.gblur", blur(False), 0, "changed"),
    ("Gaussian in, sharp after", "avfilter.gblur", blur(False), 20, "same"),
    ("Gaussian out, sharp before", "avfilter.gblur", blur(True), 6, "same"),
    ("Gaussian out, blurred end", "avfilter.gblur", blur(True), 24, "changed"),
]


def render(melt, src, out, frame, service=None, props=None):
    """Play the clip from its start to frame and keep the last image: an
    attached filter's keyframes count from the clip's in point, so a seek with
    in=frame would always show the effect's first frame."""
    seq = out[:-4] + "_seq"
    os.makedirs(seq, exist_ok=True)
    cmd = [melt, "-silent", src, "in=0", f"out={frame}"]
    if service:
        cmd += ["-attach", service] + [f"{k}={v}" for k, v in (props or {}).items()]
    cmd += ["-consumer", "avformat:" + os.path.join(seq, "%04d.png"), "vcodec=png", f"width={W}", f"height={H}"]
    subprocess.run(cmd, capture_output=True, text=True, timeout=120)
    images = sorted(os.listdir(seq))
    if images:
        shutil.copy(os.path.join(seq, images[-1]), out)


def pixels(ffmpeg, png):
    return subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-f", "rawvideo",
                           "-pix_fmt", "rgb24", "-"], check=True, capture_output=True).stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    a = ap.parse_args()
    d = tempfile.mkdtemp(prefix="pattistudio-motion-")
    src = os.path.join(d, "src.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=s=1920x1080:r=25:d=2", "-c:v", "libx264", "-pix_fmt", "yuv420p", src],
                   check=True)
    failed = 0
    for i, (name, service, props, frame, expect) in enumerate(CASES):
        ref_png, fx_png = os.path.join(d, f"ref{i}.png"), os.path.join(d, f"fx{i}.png")
        render(a.melt, src, ref_png, frame)
        render(a.melt, src, fx_png, frame, service, props)
        try:
            ref, fx = pixels(a.ffmpeg, ref_png), pixels(a.ffmpeg, fx_png)
        except subprocess.CalledProcessError:
            print(f"FAIL  {name}: no frame rendered")
            failed += 1
            continue
        diff = sum(abs(p - q) for p, q in zip(ref, fx)) / len(ref)
        gain = (sum(fx) - sum(ref)) / len(ref)
        ok = {"same": diff < 8, "changed": diff > 10, "brighter": gain > 20}[expect]
        print(f"{'ok  ' if ok else 'FAIL'}  {name}: mean diff {diff:.1f}, brightness change {gain:+.1f}")
        failed += not ok
    print(f"motion presets: {len(CASES) - failed}/{len(CASES)} passed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
