#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Gives every text plate in the Patti'studio presets a layered card look
(owner feedback 2026-12-16: the plain boxes looked unfinished):

  - a soft drop shadow below and right of the plate,
  - an accent strip that shows at the plate's left edge,
  - the plate itself on top.

A big title (60 pt or more) without a plate gets a hard drop shadow instead.

A plate is a Text: Simple (dynamictext) filter with a visible background.
The shadow and the accent are two more Text: Simple filters with the same
text in a clear colour (so they are exactly the plate's size, and follow its
keyframes), moved a little. They are marked pattistudio:plate, so running
this again changes nothing, and they are edited or removed like any filter.

    python3 scripts/elements/add_plates.py [preset name...]
"""
import os
import re
import sys

DIR = os.path.join(os.path.dirname(__file__), '..', '..', 'app', 'filter-sets')

SHADOW = '#6a000000'
SHADOW_OFFSET = (0.35, 0.9)   # % of the frame, right and down
ACCENT_OFFSET = (-0.55, 0.0)  # % of the frame, left
TEXT_SHADOW_OFFSET = (0.3, 0.55)


def accent_for(plate):
    """A strip colour that stands out against the plate colour."""
    argb = plate.lstrip('#')
    r, g, b = (int(argb[i:i + 2], 16) for i in (2, 4, 6))
    if r > 180 and g > 150:          # gold / yellow plate
        return '#ff141418'
    if r > 150 and g < 90:           # red plate
        return '#ffffd23f'
    return '#ffff2d55'               # dark plate: hot pink-red


def shift(geometry, dx, dy):
    """Move every rectangle in a (keyframed) geometry by dx, dy percent."""
    def one(m):
        x, y = float(m.group(1)), float(m.group(2))
        return '%s%% %s%%' % (('%.2f' % (x + dx)).rstrip('0').rstrip('.'),
                              ('%.2f' % (y + dy)).rstrip('0').rstrip('.'))
    return re.sub(r'(-?[\d.]+)% (-?[\d.]+)%', one, geometry)


FILTER = re.compile(r'( *)<filter id="[^"]*"([^>]*)>\n(.*?)\n\1</filter>\n', re.S)


def prop(body, name):
    m = re.search(r'<property name="%s">([^<]*)</property>' % re.escape(name), body)
    return m.group(1) if m else None


def setprop(body, name, value):
    return re.sub(r'(<property name="%s">)[^<]*(</property>)' % re.escape(name),
                  lambda m: m.group(1) + value + m.group(2), body)


def process(path):
    xml = open(path, encoding='utf-8').read()
    if 'pattistudio:plate' in xml:
        return False
    out, pos, changed = [], 0, False
    for m in FILTER.finditer(xml):
        indent, attrs, body = m.group(1), m.group(2), m.group(3)
        out.append(xml[pos:m.start()])
        pos = m.end()
        bg = prop(body, 'bgcolour')
        if prop(body, 'mlt_service') == 'dynamictext' and bg and not bg.lower().startswith('#00'):
            geometry = prop(body, 'geometry') or ''
            for colour, (dx, dy) in ((SHADOW, SHADOW_OFFSET), (accent_for(bg), ACCENT_OFFSET)):
                extra = setprop(body, 'geometry', shift(geometry, dx, dy))
                extra = setprop(extra, 'bgcolour', colour)
                extra = setprop(extra, 'fgcolour', '#00000000')
                extra = setprop(extra, 'outline', '0')
                extra += '\n%s  <property name="pattistudio:plate">1</property>' % indent
                out.append('%s<filter id="plate"%s>\n%s\n%s</filter>\n' % (indent, attrs, extra, indent))
            changed = True
        elif (prop(body, 'mlt_service') == 'dynamictext' and bg
              and int(prop(body, 'shotcut:pointSize') or 0) >= 60):
            # A big title without a plate gets a hard drop shadow for depth.
            geometry = prop(body, 'geometry') or ''
            extra = setprop(body, 'geometry', shift(geometry, *TEXT_SHADOW_OFFSET))
            extra = setprop(extra, 'fgcolour', '#b0000000')
            extra = setprop(extra, 'olcolour', '#b0000000')
            extra += '\n%s  <property name="pattistudio:plate">1</property>' % indent
            out.append('%s<filter id="plate"%s>\n%s\n%s</filter>\n' % (indent, attrs, extra, indent))
            changed = True
        out.append(m.group(0))
    out.append(xml[pos:])
    if not changed:
        return False
    text = ''.join(out)
    # Number the filters again so ids stay unique.
    count = iter(range(1000))
    text = re.sub(r'<filter id="[^"]*"', lambda _: '<filter id="filter%d"' % next(count), text)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(text)
    return True


def main(names=None):
    names = names or [n[len("Patti'studio "):] for n in sorted(os.listdir(DIR))
                      if n.startswith("Patti'studio ")]
    for name in names:
        path = os.path.join(DIR, "Patti'studio " + name)
        if os.path.exists(path) and process(path):
            print('plates', name)


if __name__ == '__main__':
    main(sys.argv[1:])
