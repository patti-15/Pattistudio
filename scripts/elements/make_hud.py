#!/usr/bin/env python3
"""Writes the Patti'studio gaming HUD presets into app/filter-sets/.

Each preset is Text: Simple (dynamictext) filters with keyframed geometry,
anchored at the playhead like the game text cards (pattistudio:anchor). The
text and place stay editable in Effect Controls. No game assets: plain
shapes and the user's own words.

    python3 scripts/elements/make_hud.py
"""
import os
import sys
from xml.sax.saxutils import escape

OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'app', 'filter-sets')


def t(seconds):
    ms = int(round(seconds * 1000))
    return '00:00:%02d.%03d' % (ms // 1000, ms % 1000)


def geo(keys):
    """keys: (seconds, type, 'x y w h', opacity); type '' linear, '~' smooth."""
    return ';'.join('%s%s=%s %s' % (t(s), k, r, o) for s, k, r, o in keys)


def text(arg, keys, size=48, fg='#ffffffff', bg='#00000000', ol='#ff000000', outline=2,
         halign='center', weight=900, pad=8):
    return {
        'argument': arg, 'geometry': geo(keys), 'family': 'Sans', 'size': str(size * 4 // 3),
        'weight': str(weight), 'style': 'normal', 'fgcolour': fg, 'bgcolour': bg,
        'olcolour': ol, 'pad': str(pad), 'halign': halign, 'valign': 'middle',
        'outline': str(outline), 'mlt_service': 'dynamictext', 'shotcut:filter': 'dynamicText',
        'shotcut:usePointSize': '1', 'shotcut:pointSize': str(size),
    }


def write(name, filters, sound=None, lead=0):
    xml = ['<?xml version="1.0" encoding="utf-8"?>',
           '<mlt LC_NUMERIC="C" version="7.42.0" root="" parent="producer0" in="00:00:00.000" out="00:09:59.960">',
           '  <producer id="producer0" in="00:00:00.000" out="00:09:59.960">',
           '    <property name="length">00:10:00.000</property>',
           '    <property name="eof">pause</property>',
           '    <property name="resource">black</property>',
           '    <property name="aspect_ratio">1</property>',
           '    <property name="mlt_service">color</property>',
           '    <property name="shotcut:filtersClipboard">1</property>',
           '    <property name="pattistudio:anchor">playhead</property>',
           '    <property name="pattistudio:lead">%s</property>' % lead]
    if sound:
        xml.append('    <property name="pattistudio:sound">%s</property>' % sound)
    for i, props in enumerate(filters):
        xml.append('    <filter id="filter%d" out="00:09:59.960">' % i)
        for k, v in props.items():
            xml.append('      <property name="%s">%s</property>' % (k, escape(v)))
        xml.append('    </filter>')
    xml += ['  </producer>', '</mlt>', '']
    path = os.path.join(OUT, "Patti'studio " + name)
    with open(path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(xml))
    print('wrote', path)


def main():
    # Kill Feed: a line slides in at the top right, stays, fades out.
    r_in, r = '104% 6% 30% 8%', '68% 6% 30% 8%'
    write('Kill Feed', [text('YOU  ✕  ENEMY', [(0, '', r_in, 0), (0.001, '~', r_in, 1), (0.25, '~', r, 1),
                                               (3.0, '~', r, 1), (3.4, '', r, 0)],
                             size=44, bg='#b0141418', outline=0, halign='right', pad=10)])
    # Combo Counter: pops and settles on the right.
    a, b, c = '64.1% 33.9% 33.8% 18.2%', '56.6% 25.4% 46.8% 31.2%', '59.2% 29% 41.6% 26%'
    write('Combo Counter', [text('x3 COMBO', [(0, '', a, 0), (0.001, '~', a, 1), (0.08, '~', b, 1),
                                              (0.18, '~', c, 1), (1.4, '~', c, 1), (1.7, '', c, 0)],
                                 size=96, fg='#ffffd54f', outline=3)], sound='sounds/Critical Ding.flac')
    # Low HP: the edges darken and flush red with a heartbeat (two quick
    # beats, a rest), and a red warning pulses with it at the bottom left.
    hp = '3% 76% 34% 16%'
    beat = [0.0, 0.18, 0.5, 0.68, 1.0, 1.18, 1.5, 1.68]
    pulse, vig, red = [(0, '', hp, 1)], [(0, 1)], [(0, 0)]
    for b in beat:
        pulse += [(b + 0.06, '~', hp, 1), (b + 0.16, '~', hp, 0.55)]
        vig += [(b + 0.06, 0.2), (b + 0.16, 0.42)]
        red += [(b + 0.06, 0.2), (b + 0.16, 0.07)]
    pulse += [(1.85, '~', hp, 1), (2.0, '', hp, 0)]
    vig += [(1.85, 0.42), (2.0, 1)]
    red += [(1.85, 0.07), (2.0, 0)]

    def keyed(points):
        return ';'.join('%s~=%s' % (t(s), v) for s, v in points)

    write('Low HP Warning', [
        # vignette opacity: 1 = no darkening, lower = darker edges. A wide
        # soft edge, not a hard ring.
        {'mlt_service': 'vignette', 'radius': '0.5', 'smooth': '1.1', 'mode': '1',
         'opacity': keyed(vig)},
        # The darkened edges (and the shadows) flush red on each beat.
        {'mlt_service': 'lift_gamma_gain', 'lift_r': keyed(red), 'lift_g': '0', 'lift_b': '0',
         'gamma_r': '1', 'gamma_g': '1', 'gamma_b': '1', 'gain_r': '1', 'gain_g': '1', 'gain_b': '1', 'shotcut:filter_version': '1'},
        text('LOW HP', pulse, size=72, fg='#ffff4040', bg='#d0160606', outline=0, pad=14),
    ], sound='sounds/Critical Ding.flac')
    # Score Popup: "+100" rises and fades.
    write('Score Popup', [text('+100', [(0, '', '35% 47% 30% 18%', 0), (0.001, '~', '35% 47% 30% 18%', 1),
                                        (0.9, '~', '35% 33% 30% 18%', 1), (1.2, '', '35% 29% 30% 18%', 0)],
                               size=96, fg='#ffffd54f', outline=3)])
    # Victory Banner: a gold banner grows from the middle.
    s, m = '50% 40% 0% 18%', '15% 38% 70% 22%'
    write('Victory Banner', [text('VICTORY', [(0, '', s, 0), (0.001, '~', s, 1), (0.3, '~', m, 1),
                                              (2.6, '~', m, 1), (3.0, '', m, 0)],
                                  size=110, fg='#ff141418', bg='#f0ffc107', outline=0, pad=16)],
          sound='sounds/Critical Ding.flac')
    # Round Start: "ROUND 1" then "FIGHT!".
    big = '20% 36% 60% 26%'
    write('Round Start', [
        text('ROUND 1', [(0, '', big, 0), (0.001, '~', big, 1), (0.95, '|', big, 1), (1.0, '|', '50% 49% 0% 0%', 0)],
             size=96),
        # White on a red plate (like Critical!): reads on any game colour,
        # lava included.
        text('FIGHT!', [(0, '|', '50% 49% 0% 0%', 0), (1.0, '~', '10% 30% 80% 38%', 1),
                        (1.15, '~', big, 1), (2.2, '', big, 1), (2.5, '', big, 0)],
             size=120, fg='#ffffffff', bg='#f0e53935', outline=0, pad=18),
    ], sound='sounds/Impact Hit.flac', lead=0)


if __name__ == '__main__':
    main()
    # Mark the frames each filter changes (see mark_active_ranges.py).
    sys.path.insert(0, os.path.dirname(__file__))
    import add_plates
    add_plates.main()
    import mark_active_ranges
    mark_active_ranges.main()
