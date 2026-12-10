#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pixel Art Project mode: zoomed pixel art must stay sharp.

The app sets the consumer's rescale to "nearest" when the project's
"pattistudio:pixelArt" flag is on (player and export). This test renders a
tiny pixel-art frame zoomed 300 % with the affine filter, once with
rescale=nearest and once with bilinear, and counts the distinct colors:
nearest neighbor must not invent in-between colors.

    python3 tests/engine/test_pixel_art.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import os
import subprocess
import sys
import tempfile


def colors(ffmpeg, png):
    raw = subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-f", "rawvideo",
                          "-pix_fmt", "rgb24", "-"], check=True, capture_output=True).stdout
    return len({raw[i:i + 3] for i in range(0, len(raw), 3)})


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pattistudio-pixelart-")
    src = os.path.join(tmp, "src.png")
    # 80x45 "game" frame: SMPTE-like bars and a checker, no smooth edges.
    subprocess.run([args.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc=size=80x45:rate=1", "-frames:v", "1", "-sws_flags", "neighbor",
                    src], check=True)
    base = colors(args.ffmpeg, src)
    results = {}
    for mode in ("nearest", "bilinear"):
        seq = os.path.join(tmp, mode)
        os.makedirs(seq)
        cmd = [args.melt, "-silent", src, "in=0", "out=0", "-attach", "affine",
               "transition.rect=-100%/-100%:300%x300%", "transition.fill=1",
               "transition.distort=0", "-profile", "atsc_720p_25", "-consumer",
               "avformat:" + os.path.join(seq, "%04d.png"), "vcodec=png", "rescale=" + mode]
        subprocess.run(cmd, check=True, capture_output=True, timeout=120)
        frames = sorted(os.listdir(seq))
        if not frames:
            print(f"FAIL {mode}: no frame rendered")
            return 1
        results[mode] = colors(args.ffmpeg, os.path.join(seq, frames[-1]))
        print(f"{mode}: {results[mode]} colors (source {base})")
    ok = results["nearest"] <= base and results["bilinear"] > 2 * results["nearest"]
    print(("PASS" if ok else "FAIL") + ": pixel art stays sharp with nearest neighbor")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
