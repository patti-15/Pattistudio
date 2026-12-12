#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Freeze & Replay and Speed Ramp write a time map for MLT's timeremap link.

This renders a counting test clip through a map shaped like Freeze & Replay
(normal, freeze, rewind, slow replay) and checks: frames hold during the
freeze, the rewind lands on an earlier source frame, and the replay plays
that part again.

    python3 tests/engine/test_time_remap.py --melt melt --ffmpeg ffmpeg
"""

import argparse
import hashlib
import os
import subprocess
import sys
import tempfile


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pattistudio-timeremap-")
    src = os.path.join(tmp, "src.mp4")
    subprocess.run([args.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc=size=320x180:rate=25:duration=6", "-c:v", "libx264", "-g", "1",
                    "-pix_fmt", "yuv420p", src], check=True)
    # 25 fps: normal to frame 25 (1.0 s), freeze 15 frames, rewind 0.4 s back
    # to 0.4 s, replay 0.6 s at 50 % (30 frames), then normal.
    time_map = "0=0;25=1;40=1;50=0.4;80=1;99=1.76"
    seq = os.path.join(tmp, "seq")
    os.makedirs(seq)
    subprocess.run([args.melt, "-silent", "-profile", "atsc_720p_25", "-chain", src, "in=0", "out=99",
                    "-link", "timeremap", "time_map=" + time_map, "image_mode=nearest",
                    "-consumer", "avformat:" + os.path.join(seq, "%03d.png"), "vcodec=png"],
                   check=True, capture_output=True, timeout=300)
    frames = sorted(os.listdir(seq))
    if len(frames) < 90:
        print(f"FAIL: rendered {len(frames)} frames")
        return 1
    md5 = [hashlib.md5(open(os.path.join(seq, f), "rb").read()).hexdigest() for f in frames]
    # Output frame n is at index n - 1 (the image sequence starts at 1).
    out = lambda n: md5[n - 1] if frames[0].startswith("001") else md5[n]
    checks = [
        ("freeze holds", out(27) == out(38)),
        ("normal play moves", out(10) != out(20)),
        ("rewind lands on an earlier frame", out(50) in [out(n) for n in range(9, 13)]),
        ("replay plays the part again", out(60) != out(50) and out(60) in md5[:25]),
    ]
    # Hit Stop: normal to frame 25, hold 4 frames, then normal speed again
    # (the source is 4 frames behind from there on).
    hit = os.path.join(tmp, "hit")
    os.makedirs(hit)
    subprocess.run([args.melt, "-silent", "-profile", "atsc_720p_25", "-chain", src, "in=0", "out=99",
                    "-link", "timeremap", "time_map=0=0;25=1;29=1;99=3.8", "image_mode=nearest",
                    "-consumer", "avformat:" + os.path.join(hit, "%03d.png"), "vcodec=png"],
                   check=True, capture_output=True, timeout=300)
    hframes = sorted(os.listdir(hit))
    hmd5 = [hashlib.md5(open(os.path.join(hit, f), "rb").read()).hexdigest() for f in hframes]
    # hmd5[k] is output frame k: the map holds frames 25 to 28 on source 1.0 s.
    checks += [
        ("hit stop holds the hit frame", len(hframes) >= 90 and hmd5[25] == hmd5[28]),
        ("hit stop plays on after the hold", hmd5[30] != hmd5[29] and hmd5[31] != hmd5[30]),
        ("hit stop continues at about normal speed", len(set(hmd5[30:50])) >= 15),
    ]
    ok = True
    for name, passed in checks:
        print(("PASS " if passed else "FAIL ") + name)
        ok &= passed
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
