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
    # A text card that fades in and out (opacity keys, see text_opacity()).
    'dynamictext': {'opacity': number_is(0)},
    # lagfun at decay 0 keeps no trail: the output is the input frame.
    'avfilter.lagfun': {'av.decay': number_is(0)},
    # Glow at 0 is not quite the untouched picture (it brightens): limiting
    # it to its keys is what a keyed glow means (a glow on the hit only).
    'frei0r.glow': {'0': number_is(0)},
    # Patti'studio Glow at strength 0 is the untouched picture.
    'pattistudio_glow': {'strength': number_is(0)},
    'frei0r.saturat0r': {'0': number_is(0.125)},
    # vignette opacity 1 = no darkening.
    'vignette': {'opacity': number_is(1)},
    'lift_gamma_gain': {**{'lift_' + c: number_is(0) for c in 'rgb'},
                        **{'gamma_' + c: number_is(1) for c in 'rgb'},
                        **{'gain_' + c: number_is(1) for c in 'rgb'}},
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


GEOMETRY_KEY = re.compile(r'^(.*?)=\s*(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(-?\d+(?:\.\d+)?)\s*$')


def text_opacity(service, props):
    """Keyed opacity of a text card, taken from its keyed geometry.

    The text presets fade in and out with the fifth geometry value, but MLT's
    qtext (MLT 7.22 to 7.42) ignores it: the cards stayed on screen for the
    whole clip, and qtext took every frame through RGBA. qtext reads the
    separate "opacity" property, which dynamictext passes on, and skips the
    frame at 0. None if the geometry is not keyed with an opacity."""
    if service != 'dynamictext' or 'geometry' not in props:
        return None
    parts = [p for p in props['geometry'].split(';') if p.strip()]
    keys = []
    for part in parts:
        m = GEOMETRY_KEY.match(part.strip())
        if not m or not KEY.match(m.group(1).strip()):
            return None
        keys.append('%s=%s' % (m.group(1).strip(), m.group(6)))
    if len(keys) < 2:
        return None
    return ';'.join(keys)


FILTER = re.compile(r'(<filter\b[^>]*>)(.*?)(\s*</filter>)', re.S)
PROP = re.compile(r'<property name="([^"]+)">(.*?)</property>', re.S)


def mark(text):
    def repl(m):
        head, body, tail = m.groups()
        body = re.sub(r'\s*<property name="pattistudio:active">.*?</property>', '', body)
        props = {n: v for n, v in PROP.findall(body)}
        indent = re.search(r'\n(\s*)<property', body)
        indent = indent.group(1) if indent else '      '
        opacity = text_opacity(props.get('mlt_service', ''), props)
        if opacity:
            body = re.sub(r'\s*<property name="opacity">.*?</property>', '', body)
            body += '\n%s<property name="opacity">%s</property>' % (indent, opacity)
            props['opacity'] = opacity
        r = active_range(props.get('mlt_service', ''), props)
        if r:
            body += '\n%s<property name="pattistudio:active">%.3f %.3f</property>' % (indent, r[0], r[1])
        return head + body + tail
    return mark_masks(FILTER.sub(repl, text))


ACTIVE = re.compile(r'<property name="pattistudio:active">(\S+) (\S+)</property>')


def mark_masks(text):
    """A mask (mask_start ... mask_apply) whose filters inside all have an
    active range is only needed while they work: give mask_start and
    mask_apply the union of their ranges. Otherwise the mask copies and
    composites every frame of the clip for nothing (Skill Spotlight: about
    50 ms a 1080p frame for the whole clip, for a 3 s effect)."""
    filters = list(FILTER.finditer(text))
    ranges = {}
    i = 0
    while i < len(filters):
        props = dict(PROP.findall(filters[i].group(2)))
        if props.get('mlt_service') != 'mask_start':
            i += 1
            continue
        j = i + 1
        inner = []
        while j < len(filters):
            p = dict(PROP.findall(filters[j].group(2)))
            if p.get('mlt_service') == 'mask_apply':
                break
            inner.append(filters[j].group(2))
            j += 1
        if j < len(filters) and inner:
            found = [ACTIVE.search(b) for b in inner]
            if all(found):
                first = min(float(m.group(1)) for m in found)
                last = max(float(m.group(2)) for m in found)
                ranges[i] = ranges[j] = (first, last)
        i = j + 1
    if not ranges:
        return text
    out, pos = [], 0
    for k, m in enumerate(filters):
        if k not in ranges:
            continue
        head, body, tail = m.groups()
        body = re.sub(r'\s*<property name="pattistudio:active">.*?</property>', '', body)
        indent = re.search(r'\n(\s*)<property', body)
        indent = indent.group(1) if indent else '      '
        body += '\n%s<property name="pattistudio:active">%.3f %.3f</property>' % (indent, *ranges[k])
        out.append(text[pos:m.start()])
        out.append(head + body + tail)
        pos = m.end()
    out.append(text[pos:])
    return ''.join(out)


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
