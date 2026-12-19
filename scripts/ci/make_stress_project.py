#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write a heavy 60 s 1080p60 test project for the export / playback stress test.

V1: six 10 s game-like clips (clip1.mp4 .. clip6.mp4), each with a typical
Patti'studio effect: color grade, zoom punch, blur in, glow look, kill text
+ vignette, none. V2: a facecam overlay (clip6 scaled into a corner) for
the first 30 s. A1: music.mp3. Track compositing as the app saves it.

    python3 scripts/ci/make_stress_project.py MEDIA_DIR OUT.mlt
    python3 scripts/ci/make_stress_project.py --make-media MEDIA_DIR   (ffmpeg)
"""
import os
import re
import subprocess
import sys
from xml.sax.saxutils import escape

FPS = 60
CLIP = 10 * FPS
TOTAL = 6 * CLIP


def make_media(d, ffmpeg="ffmpeg"):
    os.makedirs(d, exist_ok=True)
    for i in range(1, 7):
        # Long GOP and B-frames like a game recording (OBS / ShadowPlay).
        subprocess.run([ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                        "testsrc2=s=1920x1080:r=60:d=10,hue=h=%d" % (i * 50),
                        "-f", "lavfi", "-i", "sine=f=%d:d=10" % (200 + i * 50),
                        "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-g", "120",
                        "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest",
                        os.path.join(d, "clip%d.mp4" % i)], check=True)
    subprocess.run([ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i", "sine=f=330:d=60",
                    "-c:a", "aac", os.path.join(d, "music.m4a")], check=True)


def path(media, name):
    full = (media.rstrip("/\\") + "/" + name) if re.match(r"^[A-Za-z]:", media) \
        else os.path.abspath(os.path.join(media, name))
    return escape(full.replace("\\", "/"))


def props(d):
    return "".join('      <property name="%s">%s</property>\n' % (k, escape(str(v)))
                   for k, v in d.items())


def filt(service, d, inout=None):
    attr = ' in="%d" out="%d"' % inout if inout else ""
    return '    <filter%s>\n      <property name="mlt_service">%s</property>\n%s    </filter>\n' % (
        attr, service, props(d))


def t(frames):
    return frames  # frame keys


EFFECTS = [
    # Color grade look (Teal & Orange)
    [filt("lift_gamma_gain", {"lift_r": 0, "lift_g": 0.02, "lift_b": 0.05, "gamma_r": 1,
                              "gamma_g": 1, "gamma_b": 1.02, "gain_r": 1.08, "gain_g": 1.02,
                              "gain_b": 0.94}),
     filt("frei0r.saturat0r", {"0": 0.16})],
    # Zoom Punch In (qtblend, limited to its keys)
    [filt("qtblend", {"rect": "0=-12.5% -12.5% 125% 125% 1;24=0% 0% 100% 100% 1"}, (0, 24))],
    # Blur in (Gaussian, limited)
    [filt("avfilter.gblur", {"av.sigma": "0=11.5;8=3;16=0.5;24=0", "av.sigmaV": "0=11.5;8=3;16=0.5;24=0"},
          (0, 24))],
    # Dreamy Glow look
    [filt("frei0r.glow", {"0": 0.3}), filt("vignette", {"radius": 0.7, "smooth": 0.6, "opacity": 0.4})],
    # Kill text + vignette
    [filt("dynamictext", {"argument": "TRIPLE KILL", "geometry": "10% 70% 80% 20% 1",
                          "family": "Sans", "size": 96, "weight": 750, "fgcolour": "#ffffffff",
                          "olcolour": "#ff000000", "outline": 3, "halign": "center",
                          "valign": "middle"}),
     filt("vignette", {"radius": 0.6, "smooth": 0.5, "opacity": 0.3})],
    [],
]


def main():
    if sys.argv[1] == "--make-media":
        make_media(sys.argv[2])
        return 0
    media, out = sys.argv[1], sys.argv[2]
    x = ['<?xml version="1.0" standalone="no"?>\n',
         '<mlt LC_NUMERIC="C" version="7.42.0" title="Patti\'studio stress" producer="main_bin">\n',
         '  <profile description="HD 1080p 60 fps" width="1920" height="1080" progressive="1" '
         'sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" '
         'frame_rate_num="60" frame_rate_den="1" colorspace="709"/>\n',
         '  <producer id="black" in="0" out="%d">\n' % (TOTAL - 1),
         '    <property name="length">%d</property>\n    <property name="eof">pause</property>\n' % TOTAL,
         '    <property name="resource">0</property>\n    <property name="mlt_service">color</property>\n'
         '    <property name="mlt_image_format">rgba</property>\n'
         '    <property name="set.test_audio">0</property>\n  </producer>\n',
         '  <playlist id="background">\n    <entry producer="black" in="0" out="%d"/>\n  </playlist>\n'
         % (TOTAL - 1)]
    for i in range(6):
        x.append('  <producer id="v1c%d" in="0" out="%d">\n' % (i, CLIP - 1))
        x.append('    <property name="length">%d</property>\n' % CLIP)
        x.append('    <property name="resource">%s</property>\n' % path(media, "clip%d.mp4" % (i + 1)))
        x.append('    <property name="mlt_service">avformat-novalidate</property>\n')
        x.extend(EFFECTS[i])
        x.append('  </producer>\n')
    # Facecam: clip6 again, its audio off, scaled into the lower right corner.
    x.append('  <producer id="cam" in="0" out="%d">\n' % (CLIP - 1))
    x.append('    <property name="length">%d</property>\n' % CLIP)
    x.append('    <property name="resource">%s</property>\n' % path(media, "clip6.mp4"))
    x.append('    <property name="mlt_service">avformat-novalidate</property>\n')
    x.append('    <property name="audio_index">-1</property>\n')
    x.append(filt("qtblend", {"rect": "68% 66% 30% 30% 1"}))
    x.append('  </producer>\n')
    x.append('  <producer id="music" in="0" out="%d">\n' % (TOTAL - 1))
    x.append('    <property name="length">%d</property>\n' % TOTAL)
    x.append('    <property name="resource">%s</property>\n' % path(media, "music.m4a"))
    x.append('    <property name="mlt_service">avformat-novalidate</property>\n  </producer>\n')
    x.append('  <playlist id="playlist0">\n    <property name="shotcut:video">1</property>\n'
             '    <property name="shotcut:name">V1</property>\n')
    for i in range(6):
        x.append('    <entry producer="v1c%d" in="0" out="%d"/>\n' % (i, CLIP - 1))
    x.append('  </playlist>\n')
    x.append('  <playlist id="playlist1">\n    <property name="shotcut:video">1</property>\n'
             '    <property name="shotcut:name">V2</property>\n')
    for _ in range(3):
        x.append('    <entry producer="cam" in="0" out="%d"/>\n' % (CLIP - 1))
    x.append('  </playlist>\n')
    x.append('  <playlist id="playlist2">\n    <property name="shotcut:audio">1</property>\n'
             '    <property name="shotcut:name">A1</property>\n'
             '    <entry producer="music" in="0" out="%d"/>\n  </playlist>\n' % (TOTAL - 1))
    x.append('  <tractor id="tractor0" title="Shotcut version" in="0" out="%d">\n' % (TOTAL - 1))
    x.append('    <property name="shotcut">1</property>\n')
    x.append('    <track producer="background"/>\n    <track producer="playlist0"/>\n'
             '    <track producer="playlist1"/>\n    <track producer="playlist2" hide="video"/>\n')
    n = 0
    for b in (1, 2, 3):
        x.append('    <transition id="transition%d">\n' % n)
        x.append(props({"a_track": 0, "b_track": b, "mlt_service": "mix", "always_active": 1,
                        "sum": 1}).replace("      ", "      "))
        x.append('    </transition>\n')
        n += 1
    for b in (1, 2):
        x.append('    <transition id="transition%d">\n' % n)
        x.append(props({"a_track": 0 if b == 1 else 1, "b_track": b, "version": 0.1,
                        "mlt_service": "qtblend", "threads": 0, "always_active": 1}))
        x.append('    </transition>\n')
        n += 1
    x.append('  </tractor>\n</mlt>\n')
    with open(out, "w", encoding="utf-8") as f:
        f.write("".join(x))
    print("wrote", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
