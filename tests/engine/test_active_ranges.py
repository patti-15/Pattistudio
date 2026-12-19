#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A preset filter limited to its active range renders the same frames.

scripts/elements/mark_active_ranges.py marks preset filters that only change
the picture between their first and last key (pattistudio:active). The app
(limitToActiveRange() in attachedfiltersmodel.cpp) then gives such a filter
in/out points around those keys and moves the keys to count from the new in
point, so MLT skips the filter on every other frame of the clip.

For every marked filter set this renders the clip twice, with the filters as
shipped (whole clip) and limited the way the app limits them, and compares
frames before, during and after the effect: they must match.

    python3 tests/engine/test_active_ranges.py --melt melt --ffmpeg ffmpeg
"""
import argparse
import glob
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SETS = os.path.join(ROOT, "app", "filter-sets")
FPS = 30
W, H = 320, 180
FRAME = W * H * 3
CLIP = 60  # frames: 2 s, longer than every marked range
KEY = re.compile(r"^(\d+):(\d\d):(\d\d(?:[.,]\d+)?)([^0-9=\s]{0,2})$")


def shift(value, frames):
    """Util::shiftKeyframes(): clock-time keys to frame keys moved by frames."""
    if "=" not in value:
        return value
    out = []
    for part in value.split(";"):
        if not part.strip():
            continue
        k, _, v = part.partition("=")
        m = KEY.match(k.strip())
        if not m:
            return value
        f = round((int(m.group(1)) * 3600 + int(m.group(2)) * 60
                   + float(m.group(3).replace(",", "."))) * FPS)
        out.append("%d%s=%s" % (max(0, f + frames), m.group(4), v))
    return ";".join(out)


def limited(filter_xml):
    m = re.search(r'<property name="pattistudio:active">([\d.]+) ([\d.]+)</property>', filter_xml)
    if not m:
        return re.sub(r"<filter\b[^>]*>", '<filter in="0" out="%d">' % (CLIP - 1), filter_xml, count=1)
    first, last = round(float(m.group(1)) * FPS), round(float(m.group(2)) * FPS)
    out = min(CLIP - 1, first + (last - first) + 1)

    def prop(p):
        name, value = p.group(1), p.group(2)
        if name.startswith(("shotcut:", "pattistudio:", "_")) or name == "mlt_service":
            return p.group(0)
        return '<property name="%s">%s</property>' % (name, shift(value, -first))
    body = re.sub(r'<property name="([^"]+)">(.*?)</property>', prop, filter_xml, flags=re.S)
    return re.sub(r"<filter\b[^>]*>", '<filter in="%d" out="%d">' % (first, out), body, count=1)


# Services whose rest value still changes the picture a little (frei0r glow
# at 0 brightens): for them the limited range is the intended look, so the
# reference keeps them limited too and the other filters are compared.
NOT_IDENTITY_AT_REST = (">frei0r.glow<",)


def whole(filter_xml):
    if any(s in filter_xml for s in NOT_IDENTITY_AT_REST):
        return limited(filter_xml)
    return re.sub(r"<filter\b[^>]*>", '<filter in="0" out="%d">' % (CLIP - 1), filter_xml, count=1)


def render(melt, tmp, src, filters, name):
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?><mlt LC_NUMERIC="C">'
                '<producer id="p0" in="0" out="%d"><property name="resource">%s</property>'
                '<property name="mlt_service">avformat</property>%s</producer></mlt>'
                % (CLIP - 1, src, filters))
    out = os.path.join(tmp, name + ".rgb")
    subprocess.run([melt, "-silent", "-profile", "atsc_1080p_30", xml, "-consumer",
                    "avformat:" + out, "f=rawvideo", "vcodec=rawvideo", "pix_fmt=rgb24",
                    "width=%d" % W, "height=%d" % H, "an=1"], capture_output=True, timeout=300)
    data = open(out, "rb").read() if os.path.exists(out) else b""
    return [data[i:i + FRAME] for i in range(0, len(data) - FRAME + 1, FRAME)]


def diff(a, b):
    step = 7
    return sum(abs(x - y) for x, y in zip(a[::step], b[::step])) / (len(a) // step)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pattistudio-active-")
    src = os.path.join(tmp, "src.mp4")
    subprocess.run([args.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=s=1920x1080:r=30:d=3", "-c:v", "libx264", "-g", "1",
                    "-pix_fmt", "yuv420p", src], check=True)
    failed = total = 0
    for path in sorted(glob.glob(os.path.join(SETS, "Patti'studio *"))):
        text = open(path, encoding="utf-8").read()
        if "pattistudio:active" not in text:
            continue
        name = os.path.basename(path)[len("Patti'studio "):]
        # Random filters (film grain) differ on every render: not under test.
        blocks = [b for b in re.findall(r"<filter\b.*?</filter>", text, flags=re.S)
                  if ">grain<" not in b and ">oldfilm<" not in b]
        a = render(args.melt, tmp, src, "".join(whole(b) for b in blocks), "whole")
        b = render(args.melt, tmp, src, "".join(limited(b) for b in blocks), "limited")
        total += 1
        if len(a) != CLIP or len(b) != CLIP:
            print("FAIL  %s: rendered %d and %d frames" % (name, len(a), len(b)))
            failed += 1
            continue
        worst = max((diff(x, y), i) for i, (x, y) in enumerate(zip(a, b)))
        # MLT 7.42 (Windows) still sends a qtblend at rest through RGBA and
        # back (about 1.1 mean diff per filter, tests/engine/test_fast_motion.py):
        # the whole-clip reference is that much off where the limited filter
        # leaves the frame untouched. MLT 7.22 passes it through (diff 0).
        qtblends = sum(">qtblend<" in blk for blk in blocks)
        limit = 1.0 + 1.5 * qtblends
        ok = worst[0] < limit
        failed += not ok
        print("%s  %s: largest mean diff %.2f (frame %d, limit %.1f)"
              % ("ok  " if ok else "FAIL", name, worst[0], worst[1], limit))
    print("active ranges: %d/%d passed" % (total - failed, total))
    return 1 if failed or not total else 0


if __name__ == "__main__":
    sys.exit(main())
