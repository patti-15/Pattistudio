#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Patti'studio epic trailer presets (filter sets) into
app/filter-sets (owner request 2026-12-12: effects for epic gaming trailers,
like the After Effects / Premiere Pro montage toolkits).

What trailer and montage editors build by hand in those apps, as one click:
  - Trailer Grade: hard contrast, muted cool colour, vignette and 2.39:1
    bars (the "movie trailer" look).
  - Color Isolate Red: everything grey except reds (hero / blood moments).
  - Blackout Drop: the picture falls to black before the beat drop, then
    slams back with a flash, a punch-in and a shake.
  - Rumble Build: a shake and push-in that grow into the hit, then snap
    back (the riser before a drop).
  - Shockwave Hit: a lens bulge ripples out from the hit with a flash and
    a colour split (explosions, ultimates).
  - Trailer Title: a big title slams in and holds, a second line fades in
    under it (both texts editable in Effect Controls).

The hits play at the playhead (pattistudio:anchor) and every animated filter
covers only the frames it changes (mark_active_ranges.py), so a clip with a
hit costs nothing outside the hit. Built only from stock MLT / FFmpeg filters.

    python3 scripts/elements/make_trailer.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from make_gaming import affine, write  # noqa: E402
from make_looks import FPS, jitter, rect, t  # noqa: E402

# 2.39:1 bars as two filled boxes, sized from the frame height so they fit
# every preview size. Drawn in YUV: the frame stays out of RGBA, where the
# Cinematic Bars filter (qtcrop) takes it (bench_effects.py at 1080p, one
# core: whole Trailer Grade 46 fps with these, 28 fps with qtcrop).
BARS = [('avfilter.drawbox', {'av.x': 0, 'av.y': 0, 'av.w': 'iw', 'av.h': 'ih*0.128',
                              'av.color': 'black', 'av.t': 'fill'}),
        ('avfilter.drawbox', {'av.x': 0, 'av.y': 'ih*0.872', 'av.w': 'iw', 'av.h': 'ih*0.128+1',
                              'av.color': 'black', 'av.t': 'fill'})]


def shake_after(hit, frames, amp, zoom):
    """Keys for a zoom punch at `hit` that shakes and settles to 1.0."""
    keys = []
    for f in range(0, frames + 1, 2):
        p = f / frames
        z = zoom - (zoom - 1.0) * p
        keys.append('%s=%s' % (t(hit + f), rect(z, amp * (1 - p) * jitter(f, 5),
                                                  amp * 0.7 * (1 - p) * jitter(f, 6))))
    if frames % 2:
        keys.append('%s=%s' % (t(hit + frames), rect(1.0)))
    return keys


def title(arg, keys, size, fg='#ffffffff', ol='#ff000000', outline=2, weight=900, bg='#00000000',
          pad=0):
    """A Text: Simple filter; keys are (frame, type, 'x y w h', opacity).
    qtext shrinks text to fit its rectangle, so a rectangle that shrinks
    makes the title slam down from a bigger size."""
    geometry = ';'.join('%s%s=%s %s' % (t(f), k, r, o) for f, k, r, o in keys)
    return ('dynamictext', {
        'argument': arg, 'geometry': geometry, 'family': 'Sans', 'size': str(size * 4 // 3),
        'weight': str(weight), 'style': 'normal', 'fgcolour': fg, 'bgcolour': bg,
        'olcolour': ol, 'pad': str(pad), 'halign': 'center', 'valign': 'middle',
        'outline': str(outline), 'shotcut:filter': 'dynamicText',
        'shotcut:usePointSize': '1', 'shotcut:pointSize': str(size)})


def main():
    # Looks for the whole clip, graded in YUV with avfilter.eq (contrast,
    # saturation and a cool red / blue gamma tilt in one pass): about 3x
    # faster than lift_gamma_gain + saturation, which convert every frame
    # to RGBA and back (eq alone 94 fps, lift_gamma_gain alone 48 fps).
    eq = {'av.contrast': 1.18, 'av.brightness': -0.03, 'av.saturation': 0.72,
          'av.gamma_r': 0.94, 'av.gamma_b': 1.06}
    write('Trailer Grade', [
        ('avfilter.eq', eq),
        ('vignette', {'radius': 0.62, 'smooth': 0.75, 'opacity': 0.4, 'mode': 1}),
    ] + BARS, 'trailer epic cinematic movie grade dark teal contrast bars letterbox look gaming')
    write('Color Isolate Red', [
        ('avfilter.colorhold', {'av.color': '0xd02020', 'av.similarity': 0.32, 'av.blend': 0.12}),
        ('avfilter.eq', {'av.contrast': 1.12}),
    ], 'color isolate red splash selective colour keep red grey black white sin city trailer look gaming')

    # Blackout Drop: dark for 0.4 s into the drop, then the slam on the playhead.
    hit = int(0.4 * FPS)
    n = int(0.5 * FPS)
    # Every filter starts keyed at 0 with the brightness, so the frames of the
    # fade to black pass through the same filters whether the preset is
    # limited to its active frames or not (MLT brightness on YUV and on RGBA
    # differ a little on a dark frame: test_active_ranges.py).
    write('Blackout Drop', [
        ('brightness', {'level': '%s=1;%s=0;%s|=0;%s=2.2;%s=1' % (
            t(0), t(hit - 3), t(hit - 1), t(hit), t(hit + 5))}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(0), rect(1.0)), '%s=%s' % (t(hit - 1), rect(1.0))] +
                                            shake_after(hit, n, 5.0, 1.25))}),
        ('avfilter.rgbashift', {'av.rh': '%s|=0;%s|=0;%s=16;%s=0' % (t(0), t(hit - 1), t(hit), t(hit + 7)),
                                'av.bh': '%s|=0;%s|=0;%s=-16;%s=0' % (t(0), t(hit - 1), t(hit), t(hit + 7))}),
    ], 'blackout drop beat drop bass black flash slam punch shake trailer epic hit gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Trailer Boom.flac')

    # Rumble Build: 1 s of growing shake and push-in, released on the hit.
    hit = FPS
    build = ['%s=%s' % (t(f), rect(1.0 + 0.12 * (f / hit) ** 2, 3.5 * (f / hit) ** 2 * jitter(f, 7),
                                   2.5 * (f / hit) ** 2 * jitter(f, 8)))
             for f in range(0, hit, 2)]
    write('Rumble Build', [
        # The motion stays keyed (at rest) while the flash fades, like above.
        affine({'transition.rect': ';'.join(build + ['%s=%s' % (t(hit), rect(1.0)),
                                                     '%s=%s' % (t(hit + 6), rect(1.0))])}),
        ('brightness', {'level': '%s=1;%s=0.82;%s=1.9;%s=1' % (t(0), t(hit - 1), t(hit), t(hit + 6))}),
    ], 'rumble build up riser shake push in tension drop trailer epic hit gaming',
        anchor=True, lead=1.0, sound='sounds/Trailer Boom.flac')

    # Shockwave Hit: a barrel bulge that rings out (lenscorrection k1/k2),
    # zoomed in a little so the bent edges stay outside the frame. Nearest
    # pixel: bilinear is not the untouched picture even at k1 = 0 (34 dB).
    hit = int(0.12 * FPS)
    ring = (0.0, -0.55, 0.32, -0.16, 0.07, 0.0)
    k1 = ['%s|=0' % t(hit - 1)] + ['%s=%.2f' % (t(hit + 2 * i), v) for i, v in enumerate(ring)]
    write('Shockwave Hit', [
        ('avfilter.lenscorrection', {'av.k1': ';'.join(k1), 'av.k2': 0, 'av.i': 'nearest'}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(hit - 1), rect(1.0))] +
                                            shake_after(hit, int(0.4 * FPS), 3.0, 1.12))}),
        ('brightness', {'level': '%s|=1;%s=1.6;%s=1' % (t(hit - 1), t(hit), t(hit + 5))}),
        ('avfilter.rgbashift', {'av.rh': '%s|=0;%s=10;%s=0' % (t(hit - 1), t(hit), t(hit + 8)),
                                'av.bh': '%s|=0;%s=-10;%s=0' % (t(hit - 1), t(hit), t(hit + 8))}),
    ], 'shockwave shock wave ripple bulge lens distortion explosion ultimate hit trailer epic gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Impact Hit.flac')

    # Trailer Title: the title slams down from a big size with a flash, holds
    # 2.5 s and fades; a second line rises into place under it, big and
    # white enough to read on a bright game frame.
    big, final = '-25% 20% 150% 46%', '12% 38% 76% 15%'
    sub_out, sub = '12% 58.5% 76% 10%', '12% 55% 76% 10%'
    write('Trailer Title', [
        title('YOUR TITLE', [(0, '', big, 0), (1, '~', big, 1), (5, '~', final, 1),
                             (int(2.8 * FPS), '~', final, 1), (int(3.2 * FPS), '', final, 0)],
              size=220),
        title('COMING SOON', [(0, '', sub_out, 0), (int(0.5 * FPS), '', sub_out, 0),
                              (int(0.9 * FPS), '~', sub, 1), (int(2.8 * FPS), '', sub, 1),
                              (int(3.2 * FPS), '', sub, 0)],
              size=60, outline=3, weight=800),
        ('brightness', {'level': '%s|=1;%s=2.0;%s=1' % (t(4), t(5), t(10))}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(4), rect(1.0))] +
                                            shake_after(5, int(0.35 * FPS), 2.5, 1.06))}),
    ], 'trailer title slam big text epic intro cinematic coming soon heading gaming',
        anchor=True, lead=5 / FPS, sound='sounds/Trailer Boom.flac')


if __name__ == '__main__':
    main()
    # Mark the frames each filter changes (see mark_active_ranges.py).
    import mark_active_ranges
    mark_active_ranges.main()
