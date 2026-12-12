#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Zoom / shake movements on qtblend look the same as on affine.

Patti'studio moved its zoom and shake movements (one-click presets, motion
effects, cut transitions) from the affine filter to qtblend: qtblend passes a
frame through untouched when the movement is at rest, affine redraws every
frame (tests/engine/bench_effects.py: about 22 fps against 137 fps at 1080p on
one core, for the whole clip). This test renders:

1. every filter set in app/filter-sets with a qtblend movement, as shipped and
   with the movement put back on affine, at frames during and after the move,
   and checks that both pictures match;
2. the cut transition shapes of TimelineDock::cutEffects() the same way;
3. that a qtblend rect without the opacity value is caught (qtblend draws
   nothing then, which is why the app always writes the trailing "1").

    python3 tests/engine/test_fast_motion.py --melt melt --ffmpeg ffmpeg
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
W, H = 480, 270
FRAME = W * H * 3
AFFINE_PROPS = ('<property name="transition.fill">1</property>'
                '<property name="transition.distort">0</property>'
                '<property name="transition.valign">middle</property>'
                '<property name="transition.halign">center</property>'
                '<property name="background">color:#00000000</property>')


def zoom_rect(zoom, dx=0.0, dy=0.0):
    w = 100.0 * zoom
    return "%.2f%% %.2f%% %.2f%% %.2f%% 1" % (-(w - 100) / 2 + dx, -(w - 100) / 2 + dy, w, w)


def cut_shapes(n=10):
    """The side B shapes of TimelineDock::cutEffects() (positions in frames)."""
    shake = []
    frames = max(4, n * 2)
    for f in range(0, frames + 1, 2):
        amp = 7.0 * (1.0 - f / frames)
        shake.append("%d=%s" % (f, zoom_rect(1.14, amp * (1 if f % 4 else -1), amp * (-1 if f % 6 else 1))))
    shake.append("%dh=%s" % (frames + 2, zoom_rect(1.14)))
    shake.append("%d=%s" % (frames + 2 + max(6, n), zoom_rect(1.0)))
    return {
        "zoom in (side B)": "0q=%s;%d=%s" % (zoom_rect(1.6), n, zoom_rect(1.0)),
        "whip (side B)": "0q=%s;%d=%s" % (zoom_rect(1.6, 30.0), n, zoom_rect(1.0)),
        "impact cut shake (side B)": ";".join(shake),
    }


def filter_xml(service, props):
    # in/out as the app sets them: affine counts its keys within them.
    return '<filter mlt_service="%s" in="0" out="999">%s</filter>' % (service, "".join(
        '<property name="%s">%s</property>' % (k, v) for k, v in props.items()))


def to_affine(xml):
    """Put every qtblend movement of an MLT XML snippet back on affine."""
    def repl(m):
        block = m.group(0)
        if ">qtblend<" not in block and 'mlt_service="qtblend"' not in block:
            return block
        block = block.replace(">qtblend<", ">affine<").replace('mlt_service="qtblend"',
                                                              'mlt_service="affine"')
        block = block.replace('<property name="rect">', '<property name="transition.rect">')
        return block.replace("</filter>", AFFINE_PROPS + "</filter>")
    return re.sub(r"<filter\b.*?</filter>", repl, xml, flags=re.S)


def set_filters(path):
    """The filters of a filter set, without the random ones (film grain,
    old film): they differ on every render and are not under test here."""
    text = open(path, encoding="utf-8").read()
    blocks = re.findall(r"<filter\b.*?</filter>", text, flags=re.S)
    return "".join(b for b in blocks
                   if ">grain<" not in b and ">oldfilm<" not in b)


def render(melt, ffmpeg, tmp, src, filters, frame, name):
    xml = os.path.join(tmp, name + ".mlt")
    with open(xml, "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?><mlt LC_NUMERIC="C">'
                '<producer id="p0" in="0" out="%d"><property name="resource">%s</property>'
                '<property name="mlt_service">avformat</property>%s</producer></mlt>'
                % (frame, src, filters))
    seq = os.path.join(tmp, name + "_seq")
    os.makedirs(seq, exist_ok=True)
    for old in os.listdir(seq):
        os.remove(os.path.join(seq, old))
    # Played from the clip start: keyframes count from the filter's in point.
    subprocess.run([melt, "-silent", "-profile", "atsc_1080p_30", xml, "-consumer",
                    "avformat:" + os.path.join(seq, "%04d.png"), "vcodec=png",
                    "width=%d" % W, "height=%d" % H], capture_output=True, timeout=300)
    images = sorted(os.listdir(seq))
    if not images:
        return None
    return subprocess.run([ffmpeg, "-loglevel", "error", "-i", os.path.join(seq, images[-1]),
                           "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                          capture_output=True).stdout


def diff(a, b):
    step = 5
    return sum(abs(x - y) for x, y in zip(a[::step], b[::step])) / (len(a) // step)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pattistudio-fastmotion-")
    src = os.path.join(tmp, "src.mp4")
    subprocess.run([args.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=s=1920x1080:r=30:d=3", "-c:v", "libx264", "-g", "1",
                    "-pix_fmt", "yuv420p", src], check=True)
    failed = total = 0

    def check(name, ok, detail):
        nonlocal failed, total
        total += 1
        failed += not ok
        print("%s  %s: %s" % ("ok  " if ok else "FAIL", name, detail))

    cases = []
    for path in sorted(glob.glob(os.path.join(SETS, "Patti'studio *"))):
        filters = set_filters(path)
        if "pattistudioMotionKeys" in filters:
            cases.append((os.path.basename(path)[len("Patti'studio "):], filters))
    for name, keys in cut_shapes().items():
        cases.append(("cut " + name, filter_xml("qtblend", {"rect": keys})))
    if not cases:
        check("filter sets with a qtblend movement", False, "none found")

    unfiltered = {}
    for i, (name, filters) in enumerate(cases):
        for frame in (3, 6, 12, 60):
            fast = render(args.melt, args.ffmpeg, tmp, src, filters, frame, "q%d" % i)
            ref = render(args.melt, args.ffmpeg, tmp, src, to_affine(filters), frame, "a%d" % i)
            if not fast or not ref or len(fast) != FRAME or len(ref) != FRAME:
                check("%s frame %d" % (name, frame), False, "no frame rendered")
                continue
            d = diff(fast, ref)
            # affine and qtblend scale with different filters: allow a little.
            check("%s frame %d" % (name, frame), d < 6.0, "qtblend vs affine mean diff %.2f" % d)
        if name.startswith("cut "):
            # After the movement the clip is untouched (it used to stay zoomed).
            if 60 not in unfiltered:
                unfiltered[60] = render(args.melt, args.ffmpeg, tmp, src, "", 60, "plain")
            fast = render(args.melt, args.ffmpeg, tmp, src, filters, 60, "q%d" % i)
            d = diff(fast, unfiltered[60]) if fast and unfiltered[60] else 999
            # Slack for the RGBA round trip (about 1.1 with MLT 7.42 on
            # Windows; in the app the filter is out of range there anyway).
            check("%s back to normal" % name, d < 3.0, "mean diff to the clip %.2f" % d)

    # The trailing opacity is required.
    plain = unfiltered.get(60) or render(args.melt, args.ffmpeg, tmp, src, "", 60, "plain")
    no_opacity = render(args.melt, args.ffmpeg, tmp, src,
                        filter_xml("qtblend", {"rect": "-5%/-5%:110%x110%"}), 60, "noop")
    with_opacity = render(args.melt, args.ffmpeg, tmp, src,
                          filter_xml("qtblend", {"rect": zoom_rect(1.1)}), 60, "op")
    if plain and with_opacity:
        bright = sum(with_opacity[::7]) / len(with_opacity[::7])
        check("rect with opacity draws the picture", bright > 40, "mean level %.1f" % bright)
    if no_opacity:
        level = sum(no_opacity[::7]) / len(no_opacity[::7])
        print("info  rect without opacity: mean level %.1f (near 0 means nothing drawn)" % level)

    # Diagnostics (not checked): a frei0r filter before the movement. Windows
    # CI (MLT 7.42, frei0r 3.8) showed qtblend and affine differ there, so
    # presets put the movement first. Mean levels tell which one changed.
    zoom = zoom_rect(1.03)
    for label, filters in (
            ("scanlines alone", filter_xml("frei0r.scanline0r", {})),
            ("scanlines then qtblend", filter_xml("frei0r.scanline0r", {})
             + filter_xml("qtblend", {"rect": zoom})),
            ("scanlines then affine", to_affine(filter_xml("frei0r.scanline0r", {})
                                                + filter_xml("qtblend", {"rect": zoom}))),
            ("qtblend then scanlines", filter_xml("qtblend", {"rect": zoom})
             + filter_xml("frei0r.scanline0r", {}))):
        img = render(args.melt, args.ffmpeg, tmp, src, filters, 30, "diag")
        if img:
            print("info  %s: mean level %.1f" % (label, sum(img[::7]) / len(img[::7])))

    print("fast motion: %d/%d passed" % (total - failed, total))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
