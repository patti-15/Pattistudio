#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Marks the frames a one-click preset's filters actually change.

Many presets (Zoom Blur In, Critical Hit, Whip Blur Hit, ...) animate for half
a second and then rest at the untouched picture, yet their filters cover the
whole clip. frei0r / avfilter effects cost their full price even at rest, so
the clip plays and exports slower over its whole length.

For every filter of every Patti'studio filter set this script checks that all
of the filter's effect values are keyframed and are the untouched picture
before the first key and after the last key (see IDENTITY). Such a filter
gets the property

    pattistudio:active = "<first key seconds> <last key seconds>"

and AttachedFiltersModel::add() then limits the filter to those frames of the
clip (moved to the playhead for combos), so MLT skips it everywhere else.

Run after the make_*.py generators (they call it themselves):

    python3 scripts/elements/mark_active_ranges.py
"""
import glob
import os
import re
import sys

SETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'app', 'filter-sets')

FULL = (0.0, 0.0, 100.0, 100.0, 1.0)


def rect_is_full(v):
    nums = [float(x) for x in re.findall(r'-?\d+(?:\.\d+)?', v)]
    return len(nums) == 5 and '%' in v and all(abs(a - b) < 0.01 for a, b in zip(nums, FULL))


def number_is(target):
    def check(v):
        try:
            return abs(float(v) - target) < 1e-6
        except ValueError:
            return False
    return check


def invisible(v):
    """A text geometry 'x y w h opacity' with opacity 0."""
    nums = re.findall(r'-?\d+(?:\.\d+)?', v)
    return len(nums) == 5 and float(nums[-1]) == 0.0


# Effect values that leave the picture untouched, per service. Properties
# not listed (blur type, ...) do not matter for this.
IDENTITY = {
    'qtblend': {'rect': rect_is_full},
    'affine': {'transition.rect': rect_is_full, 'transition.fix_rotate_x': number_is(0)},
    'frei0r.IIRblur': {'0': number_is(0)},
    'avfilter.gblur': {'av.sigma': number_is(0), 'av.sigmaV': number_is(0)},
    'brightness': {'level': number_is(1)},
    'avfilter.dblur': {'av.radius': number_is(0)},
    'avfilter.rgbashift': {k: number_is(0) for k in
                           ('av.rh', 'av.rv', 'av.gh', 'av.gv', 'av.bh', 'av.bv')},
    'frei0r.rgbsplit0r': {'0': number_is(0.5), '1': number_is(0.5)},
    'avfilter.lenscorrection': {'av.k1': number_is(0), 'av.k2': number_is(0)},
    'avfilter.eq': {'av.contrast': number_is(1), 'av.saturation': number_is(1),
                    'av.brightness': number_is(0), 'av.gamma': number_is(1),
                    'av.gamma_r': number_is(1), 'av.gamma_g': number_is(1),
                    'av.gamma_b': number_is(1)},
    # A text card that fades in and out: qtext draws the frame through RGBA
    # even at opacity 0 (no early out for the geometry opacity), which made
    # every text template cost ~4x over the whole clip, not just its seconds.
    'dynamictext': {'geometry': invisible},
    # lagfun at decay 0 keeps no trail: the output is the input frame.
    'avfilter.lagfun': {'av.decay': number_is(0)},
    # Glow at 0 is not quite the untouched picture (it brightens): limiting
    # it to its keys is what a keyed glow means (a glow on the hit only).
    'frei0r.glow': {'0': number_is(0)},
    'frei0r.saturat0r': {'0': number_is(0.125)},
    'frei0r.contrast0r': {'0': number_is(0.5)},
}

KEY = re.compile(r'^\s*(\d+):(\d\d):(\d\d(?:[.,]\d+)?)[^0-9=\s]{0,2}$')


def keys(value):
    """[(seconds, value)] of a keyframed value, or None if not keyframed."""
    if '=' not in value:
        return None
    result = []
    for part in value.split(';'):
        if not part.strip():
            continue
        k, _, v = part.partition('=')
        m = KEY.match(k)
        if not m:
            return None
        result.append((int(m.group(1)) * 3600 + int(m.group(2)) * 60
                       + float(m.group(3).replace(',', '.')), v.strip()))
    return result or None


def active_range(service, props):
    table = IDENTITY.get(service)
    if not table:
        return None
    first, last, animated = None, None, False
    for name, is_identity in table.items():
        if name not in props:
            continue
        k = keys(props[name])
        if k is None:
            if not is_identity(props[name]):
                return None  # changes the picture everywhere
            continue
        animated = True
        if k[0][0] > 0 and not is_identity(k[0][1]):
            return None
        if not is_identity(k[-1][1]):
            return None  # stays changed after the last key
        first = k[0][0] if first is None else min(first, k[0][0])
        last = k[-1][0] if last is None else max(last, k[-1][0])
    if not animated:
        return None
    # Other keyframed properties must lie inside the range too.
    for name, value in props.items():
        k = keys(value)
        if k and name not in table:
            first, last = min(first, k[0][0]), max(last, k[-1][0])
    return first, last


FILTER = re.compile(r'(<filter\b[^>]*>)(.*?)(\s*</filter>)', re.S)
PROP = re.compile(r'<property name="([^"]+)">(.*?)</property>', re.S)


def mark(text):
    def repl(m):
        head, body, tail = m.groups()
        body = re.sub(r'\s*<property name="pattistudio:active">.*?</property>', '', body)
        props = {n: v for n, v in PROP.findall(body)}
        r = active_range(props.get('mlt_service', ''), props)
        if r:
            indent = re.search(r'\n(\s*)<property', body)
            indent = indent.group(1) if indent else '      '
            body += '\n%s<property name="pattistudio:active">%.3f %.3f</property>' % (indent, r[0], r[1])
        return head + body + tail
    return FILTER.sub(repl, text)


def main():
    changed = 0
    for path in sorted(glob.glob(os.path.join(SETS, "Patti'studio *"))):
        text = open(path, encoding='utf-8').read()
        new = mark(text)
        if new != text:
            open(path, 'w', encoding='utf-8').write(new)
            changed += 1
            print('marked', os.path.basename(path))
    print('%d filter set(s) changed' % changed)
    return 0


if __name__ == '__main__':
    sys.exit(main())
