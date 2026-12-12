#!/usr/bin/env python3
"""Basic transition checks for Patti'studio (FX-002).

Renders a red clip followed by a blue clip with a 30-frame transition through
MLT (`melt`), the same way the timeline does (luma transition + audio mix),
and inspects the middle frame of the transition:

* Dissolve (luma, no resource): centre pixel is a red/blue blend.
* Wipe left/right ("Bar Horizontal" in the transition panel = %luma01.pgm):
  the left and right edges show different source clips.
* Wipe top/bottom ("Bar Vertical" = %luma02.pgm): top and bottom differ.
* Iris ("Iris Circle" = %luma19.pgm): centre and corner differ.

Usage:
    python3 tests/engine/test_transitions.py [--melt melt] [--ffmpeg ffmpeg] [--workdir DIR]
Exit code 0 = no failures.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

W, H = 640, 360
MID = 45  # clips of 60 frames, 30-frame overlap => transition frames 30..59


def render(melt, out, resource):
    cmd = [melt, "-quiet", "-profile", "atsc_1080p_60",
           "color:#ff0000", "out=59", "color:#0000ff", "out=59",
           "-mix", "30", "-mixer", "luma"]
    if resource:
        cmd += [f"resource={resource}", "softness=0", "progressive=1"]
    cmd += ["-consumer", "avformat:" + out, "vcodec=libx264", "crf=0", "an=1",
            f"width={W}", f"height={H}", "real_time=-2", "terminate_on_pause=1"]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)


def frame(ffmpeg, path, n):
    return subprocess.run(
        [ffmpeg, "-loglevel", "error", "-i", path,
         "-vf", f"select=eq(n\\,{n}),scale={W}:{H},format=rgb24",
         "-frames:v", "1", "-f", "rawvideo", "-"], check=True, capture_output=True).stdout


def px(buf, x, y):
    i = (y * W + x) * 3
    return tuple(buf[i:i + 3])


def is_red(p):
    return p[0] > 180 and p[2] < 80


def is_blue(p):
    return p[2] > 180 and p[0] < 80


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--workdir")
    a = ap.parse_args()
    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-trans-")
    os.makedirs(d, exist_ok=True)
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    cases = [("dissolve", None), ("wipe-lr", "%luma01.pgm"),
             ("wipe-tb", "%luma02.pgm"), ("iris", "%luma19.pgm")]
    frames = {}
    for name, res in cases:
        out = os.path.join(d, name + ".mp4")
        try:
            render(a.melt, out, res)
            frames[name] = frame(a.ffmpeg, out, MID)
        except subprocess.CalledProcessError as e:
            check(False, f"[{name}] render (exit {e.returncode})")

    if "dissolve" in frames:
        f = frames["dissolve"]
        first = frame(a.ffmpeg, os.path.join(d, "dissolve.mp4"), 10)
        last = frame(a.ffmpeg, os.path.join(d, "dissolve.mp4"), 80)
        check(is_red(px(first, W // 2, H // 2)) and is_blue(px(last, W // 2, H // 2)),
              f"[dissolve] red before, blue after ({px(first, W // 2, H // 2)} -> {px(last, W // 2, H // 2)})")
        c = px(f, W // 2, H // 2)
        check(60 < c[0] < 200 and 60 < c[2] < 200, f"[dissolve] mid-frame blend {c}")
    if "wipe-lr" in frames:
        f = frames["wipe-lr"]
        l, r = px(f, 8, H // 2), px(f, W - 8, H // 2)
        check((is_red(l) and is_blue(r)) or (is_blue(l) and is_red(r)),
              f"[wipe left/right] edges differ: left {l}, right {r}")
    if "wipe-tb" in frames:
        f = frames["wipe-tb"]
        t, b = px(f, W // 2, 8), px(f, W // 2, H - 8)
        check((is_red(t) and is_blue(b)) or (is_blue(t) and is_red(b)),
              f"[wipe top/bottom] edges differ: top {t}, bottom {b}")
    if "iris" in frames:
        f = frames["iris"]
        c, k = px(f, W // 2, H // 2), px(f, 4, 4)
        check((is_red(c) and is_blue(k)) or (is_blue(c) and is_red(k)),
              f"[iris] centre {c} differs from corner {k}")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
