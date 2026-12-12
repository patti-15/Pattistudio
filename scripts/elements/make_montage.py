#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Patti'studio gaming edit / montage presets (filter sets) into
app/filter-sets (owner request 2026-12-12: keep adding what gaming edits and
montages use, without slowing the app down).

What montage editors add with plug-ins in After Effects / Premiere Pro:
  - Motion Blur: frame blending, the smooth "RSMB" look of shooter edits.
  - Edit CC: the crisp colour correction of gaming edits (contrast,
    saturation and sharpening).
  - Invert Hit: three black-and-white negative frames and a punch-in.
  - Afterimage Hit: a short ghost trail that fades after the hit.
  - Damage Flash: the picture flushes red and shakes.
  - Sniper Scope: a round scope view with a crosshair.
  - Hype Word: a word (CLUTCH, ACE, ...) slams in with a colour split and a
    shake, then fades (the text is editable).

Everything stays in YUV (avfilter.eq, unsharp, tmix, lagfun: no RGBA round
trip) and the hits cover only their frames (mark_active_ranges.py).

    python3 scripts/elements/make_montage.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from make_gaming import affine, write  # noqa: E402
from make_looks import FPS, rect, t  # noqa: E402
from make_trailer import shake_after, title  # noqa: E402


def main():
    # Looks for the whole clip.
    write('Motion Blur', [
        # Each frame mixed with its neighbours (1-2-1): smooth motion like
        # a real shutter. Best on 60 fps recordings.
        ('avfilter.tmix', {'av.frames': 3, 'av.weights': '1 2 1'}),
    ], 'motion blur smooth rsmb frame blending shutter velocity edit montage look gaming')
    write('Edit CC', [
        ('avfilter.eq', {'av.contrast': 1.12, 'av.saturation': 1.35, 'av.brightness': 0.01}),
        ('avfilter.unsharp', {'av.lx': 3, 'av.ly': 3, 'av.la': 0.9, 'av.cx': 3, 'av.cy': 3,
                              'av.ca': 0}),
    ], 'edit cc color correction crisp sharp vivid saturated contrast montage look gaming')

    hit = int(0.12 * FPS)
    # Invert Hit: a black-and-white negative for 3 frames (eq contrast -1
    # inverts the luma, saturation 0 drops the colour), with a punch-in.
    write('Invert Hit', [
        ('avfilter.eq', {'av.contrast': '%s|=1;%s|=-1;%s|=1' % (t(hit - 1), t(hit), t(hit + 3)),
                         'av.saturation': '%s|=1;%s|=0;%s|=1' % (t(hit - 1), t(hit), t(hit + 3))}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(hit - 1), rect(1.0))] +
                                            shake_after(hit, int(0.3 * FPS), 3.0, 1.15))}),
    ], 'invert negative flash hit punch kill montage edit gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Impact Hit.flac')

    # Afterimage Hit: a ghost trail on the hit that fades in half a second
    # (lagfun decay 0 is the untouched picture).
    n = int(0.6 * FPS)
    write('Afterimage Hit', [
        ('avfilter.lagfun', {'av.decay': '%s|=0;%s=0.94;%s=0' % (t(hit - 1), t(hit), t(hit + n))}),
        ('brightness', {'level': '%s|=1;%s=1.35;%s=1' % (t(hit - 1), t(hit), t(hit + 4))}),
    ], 'afterimage ghost trail echo hit flick montage edit gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Woosh.flac')

    # Damage Flash: the picture flushes red and shakes, like taking a hit
    # in game (eq gamma per channel works in YUV, no RGBA round trip).
    n = int(0.3 * FPS)
    write('Damage Flash', [
        ('avfilter.eq', {
            'av.gamma_r': '%s=1;%s=1.8;%s=1' % (t(hit - 1), t(hit), t(hit + n)),
            'av.gamma_g': '%s=1;%s=0.72;%s=1' % (t(hit - 1), t(hit), t(hit + n)),
            'av.gamma_b': '%s=1;%s=0.72;%s=1' % (t(hit - 1), t(hit), t(hit + n))}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(hit - 1), rect(1.0))] +
                                            shake_after(hit, n, 2.5, 1.05))}),
    ], 'damage hit red flash hurt pain shake low hp montage edit gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Impact Hit.flac')

    # Sniper Scope: a round scope view with a crosshair (a look for the clip
    # or the part of it you cut out). No zoom of its own: a zoom (qtblend)
    # made it 3x slower (19 vs 64 fps); add Punch Zoom or Zoom Focus for one.
    cross = 'black@0.8'
    write('Sniper Scope', [
        ('vignette', {'radius': 0.36, 'smooth': 0.06, 'opacity': 0, 'mode': 1}),
        # Lines 0.3% of the height thick, so they show at every preview size.
        ('avfilter.drawbox', {'av.x': 'iw*0.3', 'av.y': 'ih*0.4985', 'av.w': 'iw*0.4',
                              'av.h': 'ih*0.003+1', 'av.color': cross, 'av.t': 'fill'}),
        ('avfilter.drawbox', {'av.x': 'iw/2-ih*0.0015', 'av.y': 'ih*0.14', 'av.w': 'ih*0.003+1',
                              'av.h': 'ih*0.72', 'av.color': cross, 'av.t': 'fill'}),
    ], 'sniper scope zoom crosshair aim awp sight montage edit look gaming')

    # Hype Word: a word slams down with a colour split and a shake.
    big, final = '-10% 22% 120% 56%', '20% 36% 60% 26%'
    end = int(1.4 * FPS)
    write('Hype Word', [
        title('CLUTCH', [(0, '', big, 0), (1, '~', big, 1), (4, '~', final, 1),
                         (end - 6, '', final, 1), (end, '', final, 0)],
              size=200, fg='#ffffd54f', outline=4),
        # Keyed from 0 like the text, so limiting the preset to its active
        # frames renders the same frames (test_active_ranges.py).
        ('avfilter.rgbashift', {'av.rh': '%s|=0;%s|=0;%s=18;%s=0' % (t(0), t(3), t(4), t(11)),
                                'av.bh': '%s|=0;%s|=0;%s=-18;%s=0' % (t(0), t(3), t(4), t(11))}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(0), rect(1.0)), '%s=%s' % (t(3), rect(1.0))] +
                                            shake_after(4, int(0.35 * FPS), 3.5, 1.08))}),
    ], 'hype word clutch ace text slam big word kill montage edit gaming',
        anchor=True, lead=4 / FPS, sound='sounds/Impact Hit.flac')


if __name__ == '__main__':
    main()
    # Mark the frames each filter changes (see mark_active_ranges.py).
    import mark_active_ranges
    mark_active_ranges.main()
