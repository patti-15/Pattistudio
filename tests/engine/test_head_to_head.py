#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Gaming Toolkit Head to Head: the timeline parts it is built from, with
the bundled melt (the same filters and properties as
app/src/gamingtemplatebuilder.cpp).

- Timer: the "MM:SS.SS" timer shows the same text the template writes on
  the results screen (GamingTemplates::formatTime) while it runs, and holds
  the final time after the player's race ends.
- Finished player: the Freeze Frame clip of the finishing frame stays on
  that frame for its whole length.
- Framing: a 16:9 video in its half (Size, Position & Rotate, Fit) keeps its
  shape: the bars above and below show the background.

    xvfb-run -a python3 tests/engine/test_head_to_head.py --melt melt --video clip.mp4
"""

import argparse
import os
import subprocess
import sys
import tempfile

PROFILE = ('<profile width="1920" height="1080" frame_rate_num="30" frame_rate_den="1" progressive="1" '
           'sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" '
           'colorspace="709"/>')

TEXT_PROPS = """
      <property name="family">Sans</property>
      <property name="size">84</property>
      <property name="weight">800</property>
      <property name="style">normal</property>
      <property name="fgcolour">#ffffffff</property>
      <property name="bgcolour">#99000000</property>
      <property name="olcolour">#cc000000</property>
      <property name="outline">3</property>
      <property name="pad">10</property>
      <property name="halign">left</property>
      <property name="valign">bottom</property>
      <property name="geometry">19.2 32.4 921.6 1015.2 1</property>"""

TIMER = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  %s
  <producer id="bg"><property name="resource">#ff202020</property><property name="mlt_service">color</property><property name="length">120</property>
    <filter in="0" out="119">
      <property name="mlt_service">%s</property>%s%s
    </filter>
  </producer>
  <playlist id="v1"><entry producer="bg" in="0" out="119"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
"""

FREEZE = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  %s
  <chain id="c" in="{frame}" out="{last}">
    <property name="length">432000</property>
    <property name="resource">{video}</property>
    <property name="mlt_service">avformat-novalidate</property>
    <link in="{frame}" out="{last}">
      <property name="mlt_service">timeremap</property>
      <property name="speed_map">0=0</property>
      <property name="pattistudio:freeze">1</property>
    </link>
  </chain>
  <playlist id="v1"><entry producer="c" in="{frame}" out="{last}"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
""" % PROFILE

SOURCE = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  %s
  <chain id="c"><property name="resource">{video}</property><property name="mlt_service">avformat-novalidate</property></chain>
  <playlist id="v1"><entry producer="c" in="0" out="200"/></playlist>
  <tractor id="t"><track producer="v1"/></tractor>
</mlt>
""" % PROFILE

FIT = """<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C">
  %s
  <producer id="bg"><property name="resource">#ff0000ff</property><property name="mlt_service">color</property><property name="length">30</property></producer>
  <chain id="c" in="0" out="29">
    <property name="resource">{video}</property>
    <property name="mlt_service">avformat-novalidate</property>
    <filter in="0" out="29">
      <property name="mlt_service">affine</property>
      <property name="background">color:#00000000</property>
      <property name="transition.fill">1</property>
      <property name="transition.distort">0</property>
      <property name="transition.valign">middle</property>
      <property name="transition.halign">center</property>
      <property name="transition.threads">0</property>
      <property name="transition.rect">0.0 0.0 960.0 1080.0 1</property>
    </filter>
  </chain>
  <playlist id="v1"><entry producer="bg" in="0" out="29"/></playlist>
  <playlist id="v2"><entry producer="c" in="0" out="29"/></playlist>
  <tractor id="t">
    <track producer="v1"/><track producer="v2"/>
    <transition><property name="mlt_service">qtblend</property><property name="a_track">0</property><property name="b_track">1</property></transition>
  </tractor>
</mlt>
""" % PROFILE


def format_time(seconds):
    """GamingTemplates::formatTime."""
    hundredths = round(max(0.0, seconds) * 100)
    return "%02d:%05.2f" % (hundredths // 6000, (hundredths % 6000) / 100.0)


def render(melt, tmp, name, xml, frame):
    path = os.path.join(tmp, name + ".mlt")
    with open(path, "w", encoding="utf-8") as f:
        f.write(xml)
    out = os.path.join(tmp, name)
    os.makedirs(out, exist_ok=True)
    cmd = [melt, "-silent", path, "in=%d" % frame, "out=%d" % frame, "-consumer",
           "avformat:" + os.path.join(out, "%03d.png"), "vcodec=png", "pix_fmt=rgb24"]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    files = sorted(os.listdir(out))
    if not files:
        raise RuntimeError("melt wrote nothing for " + name)
    return os.path.join(out, files[0])


W, H = 192, 108


def pixels(ffmpeg, png):
    return subprocess.run([ffmpeg, "-loglevel", "error", "-i", png, "-vf", "scale=%d:%d:flags=area" % (W, H),
                           "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], check=True,
                          stdout=subprocess.PIPE).stdout


def mean_diff(a, b):
    return sum(abs(x - y) for x, y in zip(a, b)) / max(1, len(a))


def timer_xml(service, extra):
    return TIMER % (PROFILE, service, extra, TEXT_PROPS)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--video", required=True, help="a 16:9 test video, 5 s or longer, with motion")
    args = ap.parse_args()
    video = os.path.abspath(args.video)
    failures = []

    def check(ok, what):
        print(("PASS " if ok else "FAIL ") + what)
        if not ok:
            failures.append(what)

    timer = """
      <property name="format">MM:SS.SS</property>
      <property name="start">00:00:00.000</property>
      <property name="duration">00:00:02.000</property>
      <property name="offset">00:00:00.000</property>
      <property name="speed">1</property>
      <property name="direction">up</property>"""
    with tempfile.TemporaryDirectory() as tmp:
        # 1) Timer text = formatTime while running (frame 37 = 1.23 s) and
        # held at the race time (2.00 s) after the player finishes.
        for frame, seconds, what in ((37, 37 / 30.0, "running"), (90, 2.0, "held after the finish")):
            got = pixels(args.ffmpeg, render(args.melt, tmp, "timer%d" % frame, timer_xml("timer", timer), frame))
            text = '\n      <property name="argument">%s</property>' % format_time(seconds)
            want = pixels(args.ffmpeg, render(args.melt, tmp, "text%d" % frame, timer_xml("dynamictext", text), frame))
            d = mean_diff(got, want)
            check(d < 1.0, "timer %s shows %s (mean diff %.2f)" % (what, format_time(seconds), d))
        other = pixels(args.ffmpeg, render(args.melt, tmp, "text_other", timer_xml(
            "dynamictext", '\n      <property name="argument">00:07.48</property>'), 10))
        same = pixels(args.ffmpeg, render(args.melt, tmp, "timer37b", timer_xml("timer", timer), 37))
        check(mean_diff(same, other) > 0.05, "the comparison sees a different time (sanity)")

        # 2) The finished player's clip stays on the finishing frame.
        frame = 75
        xml = FREEZE.format(video=video, frame=frame, last=frame + 89)
        first = pixels(args.ffmpeg, render(args.melt, tmp, "freeze0", xml, 0))
        later = pixels(args.ffmpeg, render(args.melt, tmp, "freeze60", xml, 60))
        source = pixels(args.ffmpeg, render(args.melt, tmp, "source", SOURCE.format(video=video), frame))
        moved = pixels(args.ffmpeg, render(args.melt, tmp, "source2", SOURCE.format(video=video), frame + 60))
        check(mean_diff(first, later) < 1.0, "finished clip holds (diff %.2f)" % mean_diff(first, later))
        check(mean_diff(first, source) < 2.0, "it holds the finishing frame (diff %.2f)" % mean_diff(first, source))
        check(mean_diff(source, moved) > 2.0, "the video itself moves (sanity, diff %.2f)" % mean_diff(source, moved))

        # 3) Fit in the left half: never stretched, background above/below.
        raw = pixels(args.ffmpeg, render(args.melt, tmp, "fit", FIT.format(video=video), 10))

        def px(x, y):
            i = (y * W + x) * 3
            return raw[i], raw[i + 1], raw[i + 2]

        def is_bg(p):
            return p[2] > 200 and p[0] < 40 and p[1] < 40

        check(is_bg(px(48, 5)) and is_bg(px(48, 102)), "bars above and below the video in its half")
        middle = sum(1 for x in range(0, 96) if not is_bg(px(x, 54)))
        check(middle > 60, "the video fills the middle of its half (%d of 96)" % middle)
        check(is_bg(px(150, 54)), "the right half is left free")

    if failures:
        print("%d failure(s)" % len(failures))
        return 1
    print("all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
