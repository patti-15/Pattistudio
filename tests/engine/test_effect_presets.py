#!/usr/bin/env python3
"""Effect preset checks for Patti'studio (FX-001).

For every stock filter set named "Patti'studio *" in `app/filter-sets/`:

* every MLT service it uses must exist in the bundled MLT (`melt -query filters`);
* the filters are attached to a 1080p60 test clip and rendered with `melt`;
* frame 30 of the result must differ visibly from the unfiltered render
  (mean absolute RGB difference above a small threshold), so a filter that
  loads but does nothing is reported as a failure.

Usage:
    python3 tests/engine/test_effect_presets.py [--melt melt] [--ffmpeg ffmpeg]
        [--workdir DIR] [--allow-missing]

--allow-missing turns "service not installed" into SKIP (for dev machines
whose frei0r is older than the Windows build). CI does not use it.
Exit code 0 = no failures.
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SETS = os.path.join(ROOT, "app", "filter-sets")
SIZE = (1920, 1080)
THRESHOLD = 1.0  # mean absolute difference per channel, 0..255


def load_sets():
    result = []
    for path in sorted(glob.glob(os.path.join(SETS, "Patti'studio *"))):
        producer = ET.parse(path).getroot().find("producer")
        filters = []
        for f in producer.findall("filter"):
            props = {p.get("name"): (p.text or "") for p in f.findall("property")}
            filters.append(props)
        if " Voice " in os.path.basename(path):
            continue  # audio presets: tests/engine/test_audio.py (AUDIO-010)
        result.append((os.path.basename(path), filters))
    return result


def frame_rgb(ffmpeg, path, n=30):
    return subprocess.run(
        [ffmpeg, "-loglevel", "error", "-i", path, "-vf", f"select=eq(n\\,{n}),format=rgb24",
         "-frames:v", "1", "-f", "rawvideo", "-"],
        check=True, capture_output=True).stdout


def render(melt, src, out, filters):
    # An MLT XML file, not -attach arguments: long keyframe strings (the VHS
    # wobble) are too long for a Windows command line.
    from xml.sax.saxutils import escape, quoteattr
    xml = ['<mlt><producer id="src" in="0" out="59">',
           '<property name="resource">%s</property>' % escape(os.path.abspath(src))]
    for props in filters:
        # The app always gives a pasted filter the clip's in/out; keyframes need it.
        xml.append('<filter in="0" out="59">')
        for k, v in props.items():
            if k == "mlt_service" or not k.startswith("shotcut:"):
                xml.append('<property name=%s>%s</property>' % (quoteattr(k), escape(v)))
        xml.append('</filter>')
    xml.append('</producer></mlt>')
    path = out + ".mlt"
    with open(path, "w", encoding="utf-8") as f:
        f.write("".join(xml))
    cmd = [melt, "-quiet", "-profile", "atsc_1080p_60", path,
           "-consumer", "avformat:" + out, "vcodec=libx264", "crf=12", "preset=veryfast",
           "an=1", "real_time=-2", "terminate_on_pause=1"]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--workdir")
    ap.add_argument("--allow-missing", action="store_true")
    a = ap.parse_args()

    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-fx-")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "src.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    f"testsrc2=s={SIZE[0]}x{SIZE[1]}:r=60:d=1", "-c:v", "libx264",
                    "-pix_fmt", "yuv420p", src], check=True)
    base = os.path.join(d, "baseline.mp4")
    render(a.melt, src, base, [])

    q = subprocess.run([a.melt, "-query", "filters"], capture_output=True, text=True)
    available = {line.strip()[2:].strip() for line in (q.stdout + q.stderr).splitlines()
                 if line.strip().startswith("- ")}
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    sets = load_sets()
    check(len(sets) >= 10, f"found {len(sets)} Patti'studio effect presets")
    for name, filters in sets:
        services = [f["mlt_service"] for f in filters]
        missing = [s for s in services if s not in available]
        if missing:
            if a.allow_missing:
                print(f"SKIP [{name}] services not installed here: {', '.join(missing)}")
                continue
            check(False, f"[{name}] services available: missing {', '.join(missing)}")
            continue
        out = os.path.join(d, name.replace("'", "").replace(" ", "_") + ".mp4")
        try:
            render(a.melt, src, out, filters)
        except subprocess.CalledProcessError as e:
            check(False, f"[{name}] melt render (exit {e.returncode})")
            continue
        # Frame 6 catches start-of-clip presets (zoom punch, flash), frame 10 the
        # peak of the playhead combos (hit at 0.1 s), frame 30 the rest.
        # Glitch is random by design (glitch0r fires on some frames only), so it
        # is sampled across the whole clip and must change at least one frame.
        frames = range(3, 60, 3) if "glitch" in name.lower() else (6, 10, 30)
        diff = 0.0
        for n in frames:
            px, bpx = frame_rgb(a.ffmpeg, out, n), frame_rgb(a.ffmpeg, base, n)
            if len(px) != len(bpx):
                break
            diff = max(diff, sum(abs(x - y) for x, y in zip(px[::7], bpx[::7])) / len(px[::7]))
        check(diff > THRESHOLD, f"[{name}] visible change vs. unfiltered (mean diff {diff:.2f})")
        if name.endswith(" In"):
            # Start-of-clip presets must settle back to the untouched picture.
            px, bpx = frame_rgb(a.ffmpeg, out, 50), frame_rgb(a.ffmpeg, base, 50)
            late = sum(abs(x - y) for x, y in zip(px[::7], bpx[::7])) / len(px[::7])
            check(late < 2.0, f"[{name}] back to normal by frame 50 (mean diff {late:.2f})")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
