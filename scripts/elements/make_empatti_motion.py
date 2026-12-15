#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes part of the Empatti Motion Pack (Empatti brief, section 8) as
Patti'studio presets (filter sets) into app/filter-sets:

  - Buff Arrow Pop / Nerf Arrow Pop: green ▲▲ or red ▼▼ pops in with an
    overshoot, holds and fades (the arrows are editable text).
  - VS Impact: a big VS slams down with a white flash and a shake.
  - Chapter Title Blur: a chapter title comes into focus, holds and leaves
    out of focus (the title is editable).

    python3 scripts/elements/make_empatti_motion.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from make_gaming import affine, write  # noqa: E402
from make_looks import FPS, iir_sigma, rect, t  # noqa: E402
from make_trailer import shake_after, title  # noqa: E402


def arrow_pop(name, arrows, color, x, keywords):
    end = int(1.6 * FPS)
    big, small, final = '%s 20%% 30%% 30%%' % x, '%s 34%% 6%% 6%%' % x, '%s 26%% 22%% 22%%' % x
    write(name, [
        title(arrows, [(0, '', small, 0), (1, 'w', small, 1), (7, '', big, 1), (10, '', final, 1),
                       (end - 6, '', final, 1), (end, '', final, 0)],
              size=150, fg=color, outline=4),
    ], keywords, anchor=True, lead=1 / FPS)


def main():
    arrow_pop('Buff Arrow Pop', '▲▲', '#ff00ff66', '64%',
              'buff arrow pop up green stronger rating better update warspear gaming')
    arrow_pop('Nerf Arrow Pop', '▼▼', '#ffff1838', '64%',
              'nerf arrow pop down red weaker rating worse update warspear gaming')

    hit = 4
    end = int(1.3 * FPS)
    big, final = '-20% -10% 140% 120%', '25% 20% 50% 60%'
    write('VS Impact', [
        title('VS', [(0, '', big, 0), (hit - 1, '', big, 1), (hit, '', final, 1),
                     (end - 6, '', final, 1), (end, '', final, 0)],
              size=260, fg='#ffffd54f', outline=6),
        ('brightness', {'level': '%s|=1;%s=2.4;%s=1' % (t(0), t(hit), t(hit + 6))}),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(0), rect(1.0)), '%s=%s' % (t(hit - 1), rect(1.0))]
                                            + shake_after(hit, int(0.4 * FPS), 4.0, 1.1))}),
    ], 'vs impact versus slam fight duel tournament flash shake title warspear gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Impact Hit.flac')

    # Chapter Title Blur: the frame is out of focus while the title comes
    # in, sharp while it holds, out of focus again as it leaves.
    n, hold = int(0.4 * FPS), int(1.6 * FPS)
    end = n + hold + n
    sigma = iir_sigma(0.6)
    box = '10% 38% 80% 24%'
    write('Chapter Title Blur', [
        ('avfilter.gblur', {'av.sigma': '%s=%s;%s=0;%s=0;%s=%s' % (t(0), sigma, t(n), t(n + hold), t(end), sigma),
                            'av.sigmaV': '%s=%s;%s=0;%s=0;%s=%s' % (t(0), sigma, t(n), t(n + hold), t(end), sigma),
                            'shotcut:filter': 'blur_gaussian_av'}),
        title('CHAPTER 1', [(0, '', box, 0), (n, '', box, 1), (n + hold, '', box, 1), (end, '', box, 0)],
              size=110, fg='#ffffffff', outline=4),
    ], 'chapter title blur focus section heading youtube chapter warspear gaming',
        anchor=True, lead=0)


if __name__ == '__main__':
    main()
    import mark_active_ranges
    mark_active_ranges.main()
