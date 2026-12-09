#!/usr/bin/env python3
"""Write a small Patti'studio/Shotcut project (MLT XML) for the CI UI screenshot.

Uses the synthetic media made by tests/engine/test_render_pipeline.py:
V1 = clipA (6 s) + clipB (5 s), A1 = music (11 s). 1080p 60 fps.

Usage: make_demo_project.py MEDIA_DIR OUT.mlt
"""
import os
import re
import sys
from xml.sax.saxutils import escape

media, out = sys.argv[1], sys.argv[2]
FPS = 60
clips = [("clipA.mp4", 360), ("clipB_720p30.mp4", 300)]
music = ("music.mp3", 660)
total = sum(n for _, n in clips)


def producer(pid, name, frames):
    # Keep Windows drive paths (D:/...) as given; MSYS Python would mangle them.
    full = (media.rstrip("/\\") + "/" + name) if re.match(r"^[A-Za-z]:", media) \
        else os.path.abspath(os.path.join(media, name))
    path = escape(full.replace("\\", "/"))
    return (f'  <producer id="{pid}" in="0" out="{frames - 1}">\n'
            f'    <property name="length">{frames}</property>\n'
            f'    <property name="eof">pause</property>\n'
            f'    <property name="resource">{path}</property>\n'
            f'    <property name="mlt_service">avformat-novalidate</property>\n'
            f'    <property name="shotcut:caption">{escape(name)}</property>\n'
            f'  </producer>\n')


xml = ['<?xml version="1.0" standalone="no"?>\n',
       '<mlt LC_NUMERIC="C" version="7.42.0" title="Patti\'studio demo" producer="main_bin">\n',
       '  <profile description="HD 1080p 60 fps" width="1920" height="1080" progressive="1" '
       'sample_aspect_num="1" sample_aspect_den="1" display_aspect_num="16" display_aspect_den="9" '
       f'frame_rate_num="{FPS}" frame_rate_den="1" colorspace="709"/>\n',
       f'  <producer id="black" in="0" out="{total - 1}">\n'
       f'    <property name="length">{total}</property>\n'
       '    <property name="eof">pause</property>\n'
       '    <property name="resource">0</property>\n'
       '    <property name="mlt_service">color</property>\n'
       '    <property name="mlt_image_format">rgba</property>\n'
       '    <property name="set.test_audio">0</property>\n  </producer>\n',
       f'  <playlist id="background">\n    <entry producer="black" in="0" out="{total - 1}"/>\n  </playlist>\n']
for i, (name, n) in enumerate(clips):
    xml.append(producer(f"producer{i}", name, n))
xml.append(producer("producer9", music[0], music[1]))
# The media bin (Project > Media) lists the same files, as after an import.
bin_items = clips + [music]
for i, (name, n) in enumerate(bin_items):
    xml.append(producer(f"bin{i}", name, n))
xml.append('  <playlist id="main_bin">\n    <property name="xml_retain">1</property>\n')
for i, (_, n) in enumerate(bin_items):
    xml.append(f'    <entry producer="bin{i}" in="0" out="{n - 1}"/>\n')
xml.append('  </playlist>\n')
xml.append('  <playlist id="playlist0">\n    <property name="shotcut:video">1</property>\n'
           '    <property name="shotcut:name">V1</property>\n')
for i, (_, n) in enumerate(clips):
    xml.append(f'    <entry producer="producer{i}" in="0" out="{n - 1}"/>\n')
xml.append('  </playlist>\n')
xml.append('  <playlist id="playlist1">\n    <property name="shotcut:audio">1</property>\n'
           '    <property name="shotcut:name">A1</property>\n'
           f'    <entry producer="producer9" in="0" out="{music[1] - 1}"/>\n  </playlist>\n')
xml.append(f'  <tractor id="tractor0" title="Shotcut version" in="0" out="{total - 1}">\n'
           '    <property name="shotcut">1</property>\n'
           # Rows of the old 128 px size keep the UI test's click positions valid;
           # the test resets to the default height (Ctrl+=) near the end.
           '    <property name="shotcut:trackHeight">64</property>\n'
           '    <track producer="background"/>\n'
           '    <track producer="playlist0"/>\n'
           '    <track producer="playlist1" hide="video"/>\n'
           '    <transition id="transition0">\n'
           '      <property name="a_track">0</property>\n      <property name="b_track">1</property>\n'
           '      <property name="mlt_service">mix</property>\n'
           '      <property name="always_active">1</property>\n      <property name="sum">1</property>\n'
           '    </transition>\n'
           '    <transition id="transition1">\n'
           '      <property name="a_track">0</property>\n      <property name="b_track">1</property>\n'
           '      <property name="version">0.1</property>\n'
           '      <property name="mlt_service">frei0r.cairoblend</property>\n'
           '      <property name="always_active">1</property>\n'
           '    </transition>\n'
           '    <transition id="transition2">\n'
           '      <property name="a_track">0</property>\n      <property name="b_track">2</property>\n'
           '      <property name="mlt_service">mix</property>\n'
           '      <property name="always_active">1</property>\n      <property name="sum">1</property>\n'
           '    </transition>\n'
           '  </tractor>\n</mlt>\n')
open(out, "w", encoding="utf-8").write("".join(xml))
print("wrote", out)
