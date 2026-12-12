#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Export stress test: a heavy 60 s 1080p60 project (scripts/ci/make_stress_project.py)
rendered with melt as the app exports it, with timings.

Prints the export time and speed with a CPU encoder (libx264, render threads
= cores - 2, as EncodeDock does) and the render alone with the thread count
the app uses for a hardware encoder (cores - 1), then the render speed of each
clip's effect. Fails only if the export fails or its length is wrong.

    python3 tests/engine/stress_export.py --melt melt --ffmpeg ffmpeg --ffprobe ffprobe
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts", "ci"))
import make_stress_project as stress  # noqa: E402


def timed(cmd):
    start = time.monotonic()
    proc = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
                          timeout=1800)
    return time.monotonic() - start, proc.returncode, proc.stderr[-600:]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--ffprobe", default="ffprobe")
    ap.add_argument("--workdir")
    args = ap.parse_args()
    d = args.workdir or tempfile.mkdtemp(prefix="pattistudio-stress-")
    os.makedirs(d, exist_ok=True)
    stress.make_media(d, args.ffmpeg)
    project = os.path.join(d, "stress.mlt")
    sys.argv = ["make_stress_project.py", d, project]
    stress.main()
    cores = os.cpu_count() or 2
    cpu_threads = max(2, min(cores - 2, 8)) if cores > 2 else 1
    hw_threads = max(2, min(cores - 1, 12)) if cores > 2 else 1
    seconds = stress.TOTAL / stress.FPS
    print("cores %d; CPU-encoder render threads %d, hardware-encoder render threads %d"
          % (cores, cpu_threads, hw_threads))

    out = os.path.join(d, "stress.mp4")
    el, code, err = timed([args.melt, "-silent", project, "-consumer", "avformat:" + out,
                           "vcodec=libx264", "preset=fast", "crf=23", "acodec=aac",
                           "real_time=%d" % -cpu_threads])
    print("export libx264 fast: %.1f s for %.0f s of video (%.2fx realtime, %.1f fps)%s"
          % (el, seconds, seconds / el, stress.TOTAL / el, "" if code == 0 else " FAILED " + err))
    failures = code != 0
    if code == 0:
        info = json.loads(subprocess.run([args.ffprobe, "-v", "error", "-show_format", "-of", "json",
                                          out], capture_output=True, text=True).stdout)
        dur = float(info["format"]["duration"])
        ok = abs(dur - seconds) < 0.5
        print("export length %.2f s (%s)" % (dur, "ok" if ok else "WRONG"))
        failures |= not ok

    for label, threads in (("render only, %d threads (hardware encoder)" % hw_threads, hw_threads),
                           ("render only, %d threads (CPU encoder)" % cpu_threads, cpu_threads)):
        el, code, err = timed([args.melt, "-silent", project, "-consumer", "avformat:" + os.devnull,
                               "f=null", "vcodec=rawvideo", "an=1", "real_time=%d" % -threads])
        print("%s: %.1f s (%.1f fps)%s" % (label, el, stress.TOTAL / el,
                                         "" if code == 0 else " FAILED " + err))

    # Each V1 clip with its effect, alone.
    xml = open(project, encoding="utf-8").read()
    profile = re.search(r"<profile.*?/>", xml).group(0)
    names = ["color grade", "zoom punch (limited)", "blur in (limited)", "glow look",
             "kill text + vignette", "no effect"]
    for i, name in enumerate(names):
        clip = re.search(r'<producer id="v1c%d".*?</producer>' % i, xml, re.S).group(0)
        path = os.path.join(d, "clip%d.mlt" % i)
        with open(path, "w", encoding="utf-8") as f:
            f.write('<?xml version="1.0"?><mlt LC_NUMERIC="C">%s%s</mlt>' % (profile, clip))
        el, code, err = timed([args.melt, "-silent", path, "-consumer", "avformat:" + os.devnull,
                               "f=null", "vcodec=rawvideo", "an=1", "real_time=%d" % -hw_threads])
        print("effect %-22s %6.1f fps%s" % (name, stress.CLIP / el, "" if code == 0 else " FAILED"))
    print("stress export: %s" % ("FAILED" if failures else "ok"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
