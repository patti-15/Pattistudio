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
  - Damage Zoom: the picture punches in on the hit with a shake while a
    damage number pops, floats up and fades.
  - Victory Screen: the picture darkens, VICTORY slams down, GG follows.
  - Skill Spotlight: everything outside an oval darkens and loses colour
    while the skill name slides in (move the oval onto the skill).
  - Score Update: the tournament score pops in at the top and holds.
  - Equipment Reveal: the item comes out of the dark as a silhouette, lights
    up with a flash and pops while NEW ITEM drops in.
  - Before After Transition: grey with BEFORE until the playhead, then a
    flash and a small punch into full colour with AFTER.
  - Rating Bars: a stat name, ten bar slots and a score; the bars pop in
    one after another. The score text (8/10) sets how many bars are lit
    (pattistudio:rating, kept in step by src/presetlinks.cpp).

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

    damage_zoom()
    victory_screen()
    skill_spotlight()
    score_update()
    equipment_reveal()
    before_after()
    rating_bars()


def before_after():
    hit = int(1.5 * FPS)
    end = hit + int(2.5 * FPS)
    label, label_from = '4% 6% 30% 11%', '-30% 6% 30% 11%'
    keys = ';'.join(['%s=%s' % (t(0), rect(1.0)), '%s=%s' % (t(hit - 1), rect(1.0)),
                     '%s=%s' % (t(hit), rect(1.07)), '%s=%s' % (t(hit + 7), rect(1.0))])
    write('Before After Transition', [
        ('avfilter.eq', {'av.saturation': '%s=0.3;%s|=0.3;%s=1' % (t(0), t(hit - 1), t(hit))}),
        ('brightness', {'level': '%s=0.8;%s|=0.8;%s=2.2;%s=1' % (t(0), t(hit - 1), t(hit), t(hit + 6))}),
        affine({'transition.rect': keys}),
        title('BEFORE', [(0, '', label, 1), (hit - 1, '', label, 1), (hit, '', label, 0)],
              size=90, fg='#ffd9d9d9', outline=4),
        title('AFTER', [(0, '', label_from, 0), (hit, '', label_from, 0), (hit + 6, 'h', label, 1),
                        (end - 6, '', label, 1), (end, '', label, 0)],
              size=90, fg='#ff24ed93', outline=4),
    ], 'before after transition compare comparison old new update buff nerf flash warspear gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Woosh.flac')


ON, OFF = '#ff24ed93', '#ff3a3f47'  # lit and unlit rating bar


def rating_bars(filled=8, slots=10):
    step = 2  # frames between bars
    first = 6
    end = first + slots * step + int(2.5 * FPS)
    parts = [title('DAMAGE', [(0, '', '14% 27% 36% 14%', 0), (first, 'h', '14% 27% 36% 14%', 1),
                              (end - 6, '', '14% 27% 36% 14%', 1), (end, '', '14% 27% 36% 14%', 0)],
                   size=100, fg='#ffffffff', outline=5)]
    for i in range(slots):
        x = 14 + i * 6.2
        final, small, big = '%g%% 42%% 5%% 12%%' % x, '%g%% 46%% 5%% 4%%' % x, '%g%% 39%% 5%% 18%%' % x
        on = i < filled
        at = first + i * step
        bar = title('■', [(0, '', small, 0), (at, '', small, 0), (at + 2, '', big, 1),
                          (at + 4, '', final, 1), (end - 6, '', final, 1), (end, '', final, 0)],
                    size=120, fg=ON if on else OFF, outline=3)
        bar[1].update({'pattistudio:rating': 'slot', 'pattistudio:ratingOn': ON,
                       'pattistudio:ratingOff': OFF})
        parts.append(bar)
    score = '78% 41% 12% 14%'
    at = first + slots * step
    text = title('%d/%d' % (filled, slots), [(0, '', score, 0), (at, '', score, 0), (at + 4, 'h', score, 1),
                                             (end - 6, '', score, 1), (end, '', score, 0)],
                 size=110, fg='#ffffd54f', outline=5)
    text[1]['pattistudio:rating'] = 'score'
    parts.append(text)
    write('Rating Bars', parts,
          'rating bars score stat class rating bar chart points 8/10 damage tier warspear gaming',
          anchor=True, lead=0, sound='sounds/Critical Ding.flac')


def damage_zoom():
    hit = 5
    end = int(1.6 * FPS)
    small, big = '38% 40% 24% 12%', '10% 20% 80% 42%'
    box, up = '18% 28% 64% 28%', '18% 16% 64% 28%'
    write('Damage Zoom', [
        affine({'transition.rect': ';'.join(['%s=%s' % (t(0), rect(1.0)), '%s=%s' % (t(hit - 1), rect(1.0))]
                                            + shake_after(hit, int(0.6 * FPS), 5.0, 1.3))}),
        ('brightness', {'level': '%s|=1;%s=1.5;%s=1' % (t(0), t(hit), t(hit + 5))}),
        title('-12,345', [(0, '', small, 0), (hit - 1, '', small, 0), (hit, 'w', big, 1),
                          (hit + 5, '', box, 1), (end - 10, '', box, 1), (end, '', up, 0)],
              size=230, fg='#ffff8a1a', outline=9),
    ], 'damage zoom crit critical hit number punch shake pvp boss warspear gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Impact Hit.flac')


def victory_screen():
    hit = 6
    end = int(3.2 * FPS)
    big, final = '-30% -20% 160% 120%', '10% 28% 80% 30%'
    gg_from, gg = '35% 62% 30% 12%', '35% 60% 30% 12%'
    write('Victory Screen', [
        ('brightness', {'level': '%s=1;%s=0.45;%s=0.45;%s=1' % (t(0), t(hit), t(end - 8), t(end))}),
        title('VICTORY', [(0, '', big, 0), (hit - 1, '', big, 1), (hit, '', final, 1),
                          (end - 8, '', final, 1), (end, '', final, 0)],
              size=230, fg='#ffffd54f', outline=6),
        title('GG', [(0, '', gg_from, 0), (hit + 6, '', gg_from, 0), (hit + 14, 'h', gg, 1),
                     (end - 8, '', gg, 1), (end, '', gg, 0)],
              size=110, fg='#ffffffff', outline=4),
        affine({'transition.rect': ';'.join(['%s=%s' % (t(0), rect(1.0)), '%s=%s' % (t(hit - 1), rect(1.0))]
                                            + shake_after(hit, int(0.35 * FPS), 3.0, 1.06))}),
    ], 'victory screen win winner gg champion end match tournament title warspear gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Trailer Boom.flac')


def skill_spotlight():
    n = int(0.3 * FPS)
    end = int(3.0 * FPS)
    dim = '%s=1;%s=0.35;%s=0.35;%s=1' % (t(0), t(n), t(end - n), t(end))
    grey = '%s=1;%s=0.25;%s=0.25;%s=1' % (t(0), t(n), t(end - n), t(end))
    start, box = '-40% 72% 50% 12%', '5% 72% 50% 12%'
    write('Skill Spotlight', [
        ('mask_start', {'shotcut:filter': 'maskSimpleShape', 'filter': 'frei0r.alphaspot',
                        'filter.0': 0.3, 'filter.1': 0.5, 'filter.2': 0.45, 'filter.3': 0.16,
                        'filter.4': 0.26, 'filter.5': 0.5, 'filter.6': 0.25, 'filter.7': 1,
                        'filter.8': 0, 'filter.9': 0, 'shotcut:rect': '34% 19% 32% 52% 1'}),
        ('brightness', {'level': dim}),
        ('avfilter.eq', {'av.saturation': grey}),
        ('mask_apply', {'transition': 'qtblend', 'transition.threads': 0}),
        title('SKILL NAME', [(0, '', start, 0), (n, 'h', box, 1), (end - n, '', box, 1), (end, '', box, 0)],
              size=140, fg='#ff39ff14', outline=5, bg='#c00b0f14', pad=18),
    ], 'skill spotlight highlight ability circle focus dim name showcase warspear gaming',
        anchor=True, lead=0)


def score_update():
    end = int(3.0 * FPS)
    small, big, box = '45% 6% 10% 5%', '30% 2% 40% 20%', '35% 4% 30% 15%'
    write('Score Update', [
        title('2 - 1', [(0, '', small, 0), (1, 'w', small, 1), (7, '', big, 1), (10, '', box, 1),
                        (end - 6, '', box, 1), (end, '', box, 0)],
              size=150, fg='#ffffd54f', outline=5, bg='#c00b0f14', pad=16),
    ], 'score update tournament result points pop bo3 bo5 match warspear gaming',
        anchor=True, lead=1 / FPS)


def equipment_reveal():
    hit = int(0.6 * FPS)
    end = int(3.0 * FPS)
    # Always at least the frame's size: a smaller picture showed black
    # edges round it. The item drifts in close while dark, then pops.
    keys = ';'.join(['%s=%s' % (t(0), rect(1.14)), '%s=%s' % (t(hit - 1), rect(1.05)),
                     '%sh=%s' % (t(hit), rect(1.1)), '%s=%s' % (t(hit + 8), rect(1.0))])
    top_from, top = '20% -14% 60% 14%', '20% 6% 60% 14%'
    write('Equipment Reveal', [
        ('brightness', {'level': '%s=0.05;%s=0.2;%s=2.2;%s=1' % (t(0), t(hit - 1), t(hit), t(hit + 8))}),
        ('avfilter.eq', {'av.saturation': '%s=0;%s|=0;%s=1.25;%s=1' % (t(0), t(hit - 1), t(hit), t(hit + 10))}),
        affine({'transition.rect': keys}),
        title('NEW ITEM', [(0, '', top_from, 0), (hit, '', top_from, 0), (hit + 8, 'C', top, 1),
                           (end - 6, '', top, 1), (end, '', top, 0)],
              size=110, fg='#ffffd54f', outline=5, bg='#c0140f05', pad=14),
    ], 'equipment reveal item weapon armor drop loot new item silhouette flash showcase warspear gaming',
        anchor=True, lead=hit / FPS, sound='sounds/Critical Ding.flac')


if __name__ == '__main__':
    main()
    import add_plates
    add_plates.main()
    import mark_active_ranges
    mark_active_ranges.main()
