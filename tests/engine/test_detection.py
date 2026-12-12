#!/usr/bin/env python3
"""Scene / silence detection checks for Patti'studio (TOOLS-002).

Uses the same FFmpeg arguments as TimelineDock::detectInSelectedClip on a
generated 6 s clip: test pattern for 0-3 s, black for 3-4 s, solid red for
4-6 s (scene changes at 3 s and 4 s, black 3-4 s) and a tone with silence from 2 s to 4 s. The app seeks to the
clip in point with -ss before -i; this test does the same with in = 1 s, so the
expected times are relative to the in point (cut at 2 s, silence 1-3 s).

Usage: python3 tests/engine/test_detection.py [--ffmpeg ffmpeg] [--workdir DIR]
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile


def run(ffmpeg, src, extra, start=1.0, dur=5.0):
    cmd = [ffmpeg, "-hide_banner", "-nostats", "-ss", f"{start:.3f}", "-t", f"{dur:.3f}",
           "-i", src] + extra + ["-f", "null", "-"]
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stderr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--workdir")
    a = ap.parse_args()
    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-detect-")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "detect.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y",
                    "-f", "lavfi", "-i", "testsrc2=s=640x360:r=30:d=3",
                    "-f", "lavfi", "-i", "color=c=black:s=640x360:r=30:d=1",
                    "-f", "lavfi", "-i", "color=c=red:s=640x360:r=30:d=2",
                    "-f", "lavfi", "-i", "sine=f=440:d=6:sample_rate=48000",
                    "-filter_complex",
                    "[0:v][1:v][2:v]concat=n=3:v=1:a=0[v];"
                    "[3:a]volume=enable='between(t,2,4)':volume=0[a]",
                    "-map", "[v]", "-map", "[a]", "-c:v", "libx264", "-pix_fmt", "yuv420p",
                    "-c:a", "aac", src], check=True)
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    log = run(a.ffmpeg, src, ["-an", "-sn", "-vf", "select='gt(scene,0.35)',showinfo"])
    scenes = [float(x) for x in re.findall(r"pts_time:([0-9.]+)", log)]
    check(len(scenes) == 2 and abs(scenes[0] - 2.0) < 0.1 and abs(scenes[1] - 3.0) < 0.1,
          f"scene changes at 2.0 and 3.0 s after the in point: found {scenes}")

    log = run(a.ffmpeg, src, ["-an", "-sn", "-vf", "blackdetect=d=0.1:pix_th=0.10"])
    bs = [float(x) for x in re.findall(r"black_start:(-?[0-9.]+)", log)]
    be = [float(x) for x in re.findall(r"black_end:(-?[0-9.]+)", log)]
    check(len(bs) == 1 and len(be) == 1 and abs(bs[0] - 2.0) < 0.1 and abs(be[0] - 3.0) < 0.1,
          f"black from 2.0 to 3.0 s after the in point: found {list(zip(bs, be))}")

    log = run(a.ffmpeg, src, ["-vn", "-sn", "-af", "silencedetect=noise=-35dB:duration=0.5"])
    starts = [float(x) for x in re.findall(r"silence_start: (-?[0-9.]+)", log)]
    ends = [float(x) for x in re.findall(r"silence_end: (-?[0-9.]+)", log)]
    check(len(starts) == 1 and len(ends) == 1 and abs(starts[0] - 1.0) < 0.1
          and abs(ends[0] - 3.0) < 0.1,
          f"silence from 1.0 to 3.0 s after the in point: found {list(zip(starts, ends))}")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
