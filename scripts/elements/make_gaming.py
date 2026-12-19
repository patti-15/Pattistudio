#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Patti'studio gaming impact presets (filter sets) into
app/filter-sets: Impact Frame, Cinematic Impact, Chromatic Hit, Whip Blur
Hit (played at the playhead, like Critical Hit), and the looks Echo Trails
and Chromatic Aberration. Built only from stock MLT / frei0r / FFmpeg filters.

    python3 scripts/elements/make_gaming.py
"""
import os
import sys
from xml.sax.saxutils import escape

sys.path.insert(0, os.path.dirname(__file__))
from make_looks import FPS, OUT, dict_affine, jitter, rect, t  # noqa: E402


def write(name, filters, keywords, anchor=False, lead=0.0, sound=None):
    xml = ['<?xml version="1.0" encoding="utf-8"?>',
           '<mlt LC_NUMERIC="C" version="7.42.0" root="" parent="producer0" in="00:00:00.000" out="00:09:59.960">',
           '  <producer id="producer0" in="00:00:00.000" out="00:09:59.960">',
           '    <property name="length">00:10:00.000</property>',
           '    <property name="eof">pause</property>',
           '    <property name="resource">black</property>',
           '    <property name="aspect_ratio">1</property>',
           '    <property name="mlt_service">color</property>',
           '    <property name="shotcut:filtersClipboard">1</property>',
           '    <property name="pattistudio:keywords">%s</property>' % escape(keywords)]
    if anchor:
        xml.append('    <property name="pattistudio:anchor">playhead</property>')
        xml.append('    <property name="pattistudio:lead">%g</property>' % lead)
    if sound:
        xml.append('    <property name="pattistudio:sound">%s</property>' % escape(sound))
    for i, (service, props) in enumerate(filters):
        xml.append('    <filter id="filter%d" out="00:09:59.960">' % i)
        xml.append('      <property name="mlt_service">%s</property>' % service)
        for k, v in props.items():
            xml.append('      <property name="%s">%s</property>' % (escape(k), escape(str(v))))
        xml.append('    </filter>')
    xml += ['  </producer>', '</mlt>', '']
    path = os.path.join(OUT, "Patti'studio " + name)
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(xml))
    print('wrote', path)


def affine(props):
    return dict_affine(props)  # qtblend unless it rotates


def ease(start, end, frames, kind='e', after=None):
    """Two keys: start at 0 easing to end at `frames`, held after."""
    return '%s%s=%s;%s=%s' % (t(0), kind, start, t(frames), end if after is None else after)


def shake_keys(frames, amp, zoom=1.08):
    keys = ['%s=%s' % (t(f), rect(zoom, amp * (1 - f / frames) * jitter(f, 1),
                                   amp * 0.7 * (1 - f / frames) * jitter(f, 2)))
            for f in range(0, frames, 2)]
    return ';'.join(keys + ['%s=%s' % (t(frames), rect(1.0))])


def main():
    hit = int(0.12 * FPS)  # the hit lands this long after the anchor

    # Impact Frame (anime / fragmovie): 3 frames of hard black-and-white
    # contrast at the hit, then back to normal.
    on, off = t(hit), t(hit + 3)
    write('Impact Frame', [
        ('frei0r.saturat0r', {'0': '%s|=0.125;%s|=0;%s|=0.125' % (t(0), on, off)}),
        ('frei0r.contrast0r', {'0': '%s|=0.5;%s|=0.95;%s|=0.5' % (t(0), on, off)}),
        ('brightness', {'level': '%s|=1;%s|=1.25;%s|=1' % (t(0), on, off)}),
    ], 'impact frame hit black white contrast anime kill fragmovie gaming',
        anchor=True, lead=0.12, sound='sounds/Impact Hit.flac')

    # Cinematic Impact: punch zoom + shake + directional blur + glow + flash
    # + a short colour split, all settling within half a second.
    n = int(0.5 * FPS)
    write('Cinematic Impact', [
        affine({'transition.rect': '%s=%s;%s~=%s;%s' % (
            t(0), rect(1.0), t(hit), rect(1.22),
            ';'.join('%s=%s' % (t(hit + f), rect(1.22 - 0.22 * f / n, 5 * (1 - f / n) * jitter(f, 1),
                                                    3.5 * (1 - f / n) * jitter(f, 2)))
                     for f in range(2, n + 1, 2)))}),
        ('avfilter.dblur', {'av.angle': 0, 'av.radius': '%s|=0;%s=22;%s=0' % (t(0), t(hit), t(hit + 6))}),
        # The glow comes in on the hit and fades with its strength (at 0 the
        # picture is untouched, so it is limited to the hit).
        ('pattistudio_glow', {'0': 0.35, 'strength': '%s|=0;%s=1;%s=0' % (t(hit - 1), t(hit), t(hit + 8))}),
        ('brightness', {'level': '%s|=1;%s=1.7;%s=1' % (t(0), t(hit), t(hit + 4))}),
        ('avfilter.rgbashift', {'av.rh': '%s|=0;%s=14;%s=0' % (t(0), t(hit), t(hit + 8)),
                                'av.bh': '%s|=0;%s=-14;%s=0' % (t(0), t(hit), t(hit + 8))}),
    ], 'cinematic impact hit zoom shake blur glow flash combo kill fragmovie gaming',
        anchor=True, lead=0.12, sound='sounds/Impact Hit.flac')

    # Chromatic Hit: the colour channels split at the hit and snap back.
    write('Chromatic Hit', [
        affine({'transition.rect': '%s=%s;%s' % (t(0), rect(1.0), ';'.join(
            '%s=%s' % (t(hit + f), rect(1.04, 2.5 * (1 - f / 10) * jitter(f, 3), 2 * (1 - f / 10) * jitter(f, 4)))
            for f in range(0, 11, 2)))}),
        ('avfilter.rgbashift', {'av.rh': '%s|=0;%s=30;%s=0' % (t(0), t(hit), t(hit + 9)),
                                'av.bh': '%s|=0;%s=-30;%s=0' % (t(0), t(hit), t(hit + 9))}),
    ], 'chromatic aberration hit rgb split shift glitch gaming',
        anchor=True, lead=0.12)

    # Whip Blur Hit: a sideways directional blur and push at the hit.
    write('Whip Blur Hit', [
        affine({'transition.rect': '%s=%s;%s=%s;%s~=%s' % (
            t(0), rect(1.0), t(hit), rect(1.1, -6), t(hit + 7), rect(1.0))}),
        ('avfilter.dblur', {'av.angle': 0, 'av.radius': '%s|=0;%s=40;%s=0' % (t(0), t(hit), t(hit + 6))}),
    ], 'whip directional motion blur hit swipe fast gaming',
        anchor=True, lead=0.12, sound='sounds/Woosh.flac')

    # Looks for the whole clip.
    write('Echo Trails', [
        ('avfilter.lagfun', {'av.decay': 0.93}),
    ], 'echo afterimage motion trails ghost lag gaming look')
    write('Chromatic Aberration', [
        ('avfilter.rgbashift', {'av.rh': 4, 'av.bh': -4}),
        ('vignette', {'radius': 0.7, 'smooth': 0.8, 'opacity': 0.35, 'mode': 1}),
    ], 'chromatic aberration rgb lens fringe look gaming')


if __name__ == '__main__':
    main()
    # Mark the frames each filter changes (see mark_active_ranges.py).
    import mark_active_ranges
    mark_active_ranges.main()
