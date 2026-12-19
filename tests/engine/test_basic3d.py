#!/usr/bin/env python3
"""Basic 3D filter check (FX-003).

The Basic 3D filter (app/src/qml/filters/basic_3d) projects the frame corners in
QML and drives frei0r.c0rners. This test uses the same projection and checks with
the bundled melt that:
  1. swivel = tilt = distance = 0 leaves the picture unchanged,
  2. swivel 30, tilt 15, distance 20 changes the picture and leaves the frame
     corners empty (transparent, rendered black here).
"""
import argparse
import math
import os
import shutil
import subprocess
import sys
import tempfile

W, H = 640, 360


def corners(swivel, tilt, distance, w=W, h=H):
    # Keep in sync with updateCorners() in basic_3d/ui.qml.
    s, t = math.radians(swivel), math.radians(tilt)
    f = 2 * max(w, h)
    dz = distance / 100 * 2 * f
    out = []
    for x, y in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)):
        x1, z1 = x * math.cos(s), -x * math.sin(s)
        y2 = y * math.cos(t) - z1 * math.sin(t)
        z2 = y * math.sin(t) + z1 * math.cos(t)
        scale = f / max(f + z2 + dz, 1)
        out += [(x1 * scale / w + 0.5 + 1) / 3, (y2 * scale / h + 0.5 + 1) / 3]
    return out


def render(melt, src, out, params, fmt="rgb24", last=0):
    cmd = [melt, "-quiet", "-profile", "atsc_720p_30", src, "in=0", f"out={last}"]
    if params is not None:
        cmd += ["-attach", "frei0r.c0rners"] + [f"{i}={v}" for i, v in enumerate(params)]
        cmd += ["8=0", "11=0.333333", "12=1", "13=0.01", "14=0.5"]
    cmd += ["-consumer", "avformat:" + out, "vcodec=rawvideo", f"pix_fmt={fmt}", "f=rawvideo",
            f"s={W}x{H}", f"frames={last + 1}"]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    return open(out, "rb").read()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--workdir")
    a = ap.parse_args()
    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-b3d-")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "src.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=s=1280x720:r=30:d=1", "-pix_fmt", "yuv420p", src], check=True)
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    base = render(a.melt, src, os.path.join(d, "base.rgb"), None)
    flat = render(a.melt, src, os.path.join(d, "flat.rgb"), corners(0, 0, 0))
    turned = render(a.melt, src, os.path.join(d, "turned.rgb"), corners(30, 15, 20))
    check(len(base) == len(flat) == len(turned) == W * H * 3, f"frame size {W}x{H} rgb24")

    def diff(x, y):
        return sum(abs(p - q) for p, q in zip(x[::11], y[::11])) / len(x[::11])

    d0 = diff(base, flat)
    check(d0 < 3.0, f"swivel/tilt/distance 0 keeps the picture (mean diff {d0:.2f})")
    d1 = diff(base, turned)
    check(d1 > 20.0, f"swivel 30, tilt 15, distance 20 changes the picture (mean diff {d1:.2f})")
    corner = turned[0:3]
    check(max(corner) < 16, f"top-left corner is empty after the turn (rgb {tuple(corner)})")
    png = os.path.join(d, "alpha.png")
    blank = bytes(1280 * 4)
    stripe = bytes(490 * 4) + bytes((255, 0, 0, 180)) * 310 + bytes(480 * 4)
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba",
                    "-s", "1280x720", "-i", "-", "-frames:v", "1", png],
                   input=blank * 130 + stripe * 440 + blank * 150, check=True)
    keys = [f"0={x};4={y}" for x, y in zip(corners(0, 0, 0), corners(30, 10, 5))]
    rgba = render(a.melt, png, os.path.join(d, "pose.raw"), keys, "rgba", 4)
    size = W * H * 4
    check(len(rgba) == 5 * size, "five animated RGBA frames")
    first, middle, last = rgba[:size], rgba[2*size:3*size], rgba[-size:]
    check(first != middle and middle != last, "3D corner animation interpolates")
    for frame in (first, middle, last):
        check(frame[(160*W+120)*4+3] == 0 and abs(frame[(180*W+320)*4+3] - 180) < 3,
              "transparent background and semi-transparent center preserved")
    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
