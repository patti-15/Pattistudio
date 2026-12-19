#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the "How Good Is It? - Seeker" text presets into app/filter-sets/.

Text: Simple filters anchored at the playhead, like the HUD presets
(make_hud.py), in the Seeker palette: Void Black plates, Silver text,
Assassin Violet and Blood Crimson accents. Every word stays editable in
Effect Controls (the class, the chapter, the rating).

    python3 scripts/elements/make_seeker.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from make_hud import t, text, write  # noqa: E402

SILVER = '#ffe5e7eb'
VIOLET = '#ffa855f7'
CRIMSON = '#ffd81838'
GOLD = '#ffffd166'
PLATE = '#e0050508'


def keyed(points):
    return ';'.join('%s~=%s' % (t(s), v) for s, v in points)


def main():
    # REPLAY: a small tag with a blinking crimson dot just left of it, for a
    # moment shown again (the brief asks for a REPLAY label). Low on the
    # left, clear of the health bars at the top.
    tag, dot = '4.6% 56% 11% 6.5%', '2.2% 56% 2.4% 6.5%'
    blink = [(0, '', dot, 0), (0.001, '', dot, 1)]
    for k in range(1, 8):
        blink.append((k * 0.5 - 0.25, '', dot, 1 if k % 2 == 0 else 0.15))
    blink += [(3.8, '', dot, 1), (4.0, '', dot, 0)]
    write('Seeker Replay Tag', [
        text('REPLAY', [(0, '', tag, 0), (0.15, '~', tag, 1), (3.8, '~', tag, 1), (4.0, '', tag, 0)],
             size=34, fg=SILVER, bg=PLATE, outline=0, pad=10, weight=800),
        text('●', blink, size=34, fg=CRIMSON, ol='#ff050508', outline=2, pad=0),
    ])

    # Chapter Tag: "01 / 2V2 ARENA • PLAYER RATING 9.0/10" slides in at the
    # lower left for two seconds, clear of the game's bars and names.
    off, on = '-60% 66% 56% 7%', '2.5% 66% 56% 7%'
    write('Seeker Chapter Tag', [
        text('01 / 2V2 ARENA  •  PLAYER RATING 9.0/10',
             [(0, '', off, 1), (0.35, '~', on, 1), (2.0, '~', on, 1), (2.3, '', on, 0)],
             size=34, fg=SILVER, bg=PLATE, outline=0, pad=12, halign='left', weight=800),
    ], sound='sounds/UI Click.flac')

    # Chapter Card: a full chapter title over the picture for about two
    # seconds, the picture blurred and darkened under it. CHAPTER 02 in
    # violet, the mode big in silver, a line in crimson, each a beat apart.
    small, big, line = '20% 30% 60% 9%', '10% 38% 80% 20%', '20% 58% 60% 9%'
    low = lambda r: r.replace(r.split()[1], '%g%%' % (float(r.split()[1][:-1]) + 3))  # noqa: E731
    sigma = keyed([(0, 0), (0.25, 12), (1.9, 12), (2.3, 0)])
    write('Seeker Chapter Card', [
        {'mlt_service': 'avfilter.gblur', 'av.sigma': sigma, 'av.sigmaV': sigma,
         'shotcut:filter': 'blur_gaussian_av'},
        {'mlt_service': 'brightness', 'shotcut:filter': 'brightness',
         'level': keyed([(0, 1), (0.25, 0.55), (1.9, 0.55), (2.3, 1)])},
        text('CHAPTER 02', [(0, '', low(small), 0), (0.2, '~', small, 1), (1.9, '~', small, 1),
                            (2.2, '', small, 0)], size=40, fg=VIOLET, outline=2, weight=800),
        text('5V5 ARENA', [(0, '', low(big), 0), (0.15, '', low(big), 0), (0.4, '~', big, 1),
                           (1.95, '~', big, 1), (2.25, '', big, 0)], size=120, fg=SILVER, outline=3),
        text('THE BATTLE EXPANDS', [(0, '', low(line), 0), (0.35, '', low(line), 0), (0.6, '~', line, 1),
                                    (2.0, '~', line, 1), (2.3, '', line, 0)],
             size=48, fg=CRIMSON, outline=3, weight=900),
    ], sound='sounds/Dagger Swish.flac')

    # The question at the end of the last strike: the frame holds, darkens
    # and blurs, "SO..." and then "HOW GOOD IS SEEKER?".
    so, q = '30% 36% 40% 14%', '5% 44% 90% 18%'
    sigma = keyed([(0, 0), (0.4, 14)])
    write('Seeker Final Question', [
        {'mlt_service': 'avfilter.gblur', 'av.sigma': sigma, 'av.sigmaV': sigma,
         'shotcut:filter': 'blur_gaussian_av'},
        {'mlt_service': 'brightness', 'shotcut:filter': 'brightness',
         'level': keyed([(0, 1), (0.4, 0.4)])},
        text('SO…', [(0, '', so, 0), (0.3, '', so, 0), (0.6, '~', so, 1), (1.3, '~', so, 1),
                     (1.5, '', so, 0)], size=70, fg=SILVER, outline=2, weight=700),
        text('HOW GOOD IS SEEKER?', [(0, '', q, 0), (1.4, '', q, 0), (1.7, '~', q, 1)],
             size=110, fg=SILVER, outline=3),
    ], sound='sounds/Heartbeat.flac')

    # The rating change line under a stat: "ARENA • 8.5 → 9.0" (the brief's
    # bridge from the ratings into gameplay), gold numbers on a plate.
    r0, r1 = '25% 42% 50% 12%', '25% 40% 50% 12%'
    write('Seeker Rating Line', [
        text('ARENA  •  8.5  →  9.0', [(0, '', r0, 0), (0.25, '~', r1, 1), (1.8, '~', r1, 1),
                                       (2.1, '', r1, 0)],
             size=64, fg=GOLD, bg=PLATE, outline=0, pad=16, weight=800),
    ])


if __name__ == '__main__':
    main()
    sys.path.insert(0, os.path.dirname(__file__))
    import add_plates
    add_plates.main()
    import mark_active_ranges
    mark_active_ranges.main()
