#!/usr/bin/env python3
"""Effect speed benchmark (owner priority 2026-12-11: smooth playback, faster export).

Renders N frames of a 1080p60 test clip through every Patti'studio filter set
(app/filter-sets/Patti'studio *) with melt, one render thread, and prints the
frames per second of each one next to the unfiltered clip. Effects that cannot
keep up with 60 fps on one core are the ones that make playback stutter and
slow down export.

    python3 tests/engine/bench_effects.py --melt melt [--frames 120] [--scale 1080]
        [--only Glow] [--out bench.json]

--scale 480 renders at the player's Standard preview size (854x480) instead of
1920x1080; that is what the player renders while editing.

The numbers depend on the machine: compare effects with each other and with
the "(none)" line of the same run, not across machines.
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SETS = os.path.join(ROOT, "app", "filter-sets")

PROFILE = """description=1080p60
frame_rate_num=60
frame_rate_den=1
width={w}
height={h}
progressive=1
sample_aspect_num=1
sample_aspect_den=1
display_aspect_num=16
display_aspect_den=9
colorspace=709
"""


def make_source(path, frames):
    seconds = frames / 60.0 + 1
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y",
                    "-f", "lavfi", "-i", "testsrc2=size=1920x1080:rate=60:duration=%g" % seconds,
                    "-c:v", "libx264", "-preset", "veryfast", "-g", "60",
                    "-pix_fmt", "yuv420p", path], check=True)


def filters_of(set_path):
    """The <filter> elements of a filter set, with in/out removed."""
    root = ET.parse(set_path).getroot()
    producer = root.find("producer")
    result = []
    for f in producer.findall("filter") if producer is not None else []:
        for key in ("in", "out"):
            f.attrib.pop(key, None)
        result.append(f)
    return result


def write_xml(path, source, filters, frames):
    mlt = ET.Element("mlt", {"LC_NUMERIC": "C"})
    producer = ET.SubElement(mlt, "producer", {"id": "p0", "in": "0", "out": str(frames - 1)})
    for name, value in (("resource", source), ("mlt_service", "avformat")):
        p = ET.SubElement(producer, "property", {"name": name})
        p.text = value
    for f in filters:
        producer.append(f)
    ET.ElementTree(mlt).write(path, encoding="utf-8", xml_declaration=True)


def bench(melt, profile, xml, threads):
    cmd = [melt, "-silent", "-profile", profile, xml,
           "-consumer", "avformat:" + os.devnull, "f=null", "vcodec=rawvideo", "an=1",
           "real_time=%d" % -threads, "terminate_on_pause=1"]
    start = time.monotonic()
    proc = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
                          timeout=900)
    elapsed = time.monotonic() - start
    return elapsed, proc.returncode, proc.stderr[-400:]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--frames", type=int, default=120)
    ap.add_argument("--scale", type=int, default=1080, help="output height (1080 or 480)")
    ap.add_argument("--threads", type=int, default=1)
    ap.add_argument("--only", help="substring of the filter set names to run")
    ap.add_argument("--out")
    args = ap.parse_args()

    tmp = tempfile.mkdtemp(prefix="bench_effects_")
    source = os.path.join(tmp, "src.mp4")
    make_source(source, args.frames)
    h = args.scale
    w = int(round(h * 16 / 9 / 2)) * 2
    profile = os.path.join(tmp, "profile.txt")
    with open(profile, "w") as f:
        f.write(PROFILE.format(w=w, h=h))

    sets = sorted(glob.glob(os.path.join(SETS, "Patti'studio *")))
    if args.only:
        sets = [s for s in sets if args.only.lower() in os.path.basename(s).lower()]
    runs = [("(none)", [])] + [(os.path.basename(s)[len("Patti'studio "):], filters_of(s))
                               for s in sets]
    results = []
    base = None
    print("%-28s %8s %8s  %s" % ("effect", "fps", "x none", "services"))
    for name, filters in runs:
        xml = os.path.join(tmp, "run.mlt")
        write_xml(xml, source, filters, args.frames)
        elapsed, code, err = bench(args.melt, profile, xml, args.threads)
        fps = args.frames / elapsed if elapsed > 0 else 0
        if base is None:
            base = fps
        services = [f.findtext("property[@name='mlt_service']") for f in filters]
        services = [s for s in services if s]
        results.append({"effect": name, "fps": round(fps, 1), "ok": code == 0,
                         "services": services})
        print("%-28s %8.1f %8.2f  %s%s" % (name, fps, base / fps if fps else 0,
                                           ",".join(services),
                                           "" if code == 0 else "  ERROR " + err.strip()[-120:]))
        sys.stdout.flush()
    if args.out:
        with open(args.out, "w") as f:
            json.dump({"frames": args.frames, "height": h, "threads": args.threads,
                       "results": results}, f, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
