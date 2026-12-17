#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Thermal Vision, Vaporwave, Horror, Level Up, Headshot and
Respawn presets into app/filter-sets.

    python3 scripts/elements/make_presets_r13.py app/filter-sets
"""
import math, sys
from pathlib import Path
OUT = Path(sys.argv[1])
HEAD = '''<?xml version="1.0" encoding="utf-8"?>
<mlt LC_NUMERIC="C" version="7.42.0" root="" parent="producer0" in="00:00:00.000" out="00:09:59.960">
  <producer id="producer0" in="00:00:00.000" out="00:09:59.960">
    <property name="length">00:10:00.000</property>
    <property name="eof">pause</property>
    <property name="resource">black</property>
    <property name="aspect_ratio">1</property>
    <property name="mlt_service">color</property>
    <property name="shotcut:filtersClipboard">1</property>
'''
def ts(t): return f"00:00:{t:06.3f}"
def keys(pairs, ease=''):  # [(t, v)]
    return ';'.join(f"{ts(t)}{ease if i < len(pairs)-1 else ''}={v}" for i, (t, v) in enumerate(pairs))
def rect(z, dx=0, dy=0):
    w = 100*z; o = -(w-100)/2
    return f"{o+dx:.2f}% {o+dy:.2f}% {w:.2f}% {w:.2f}% 1"
def filt(i, props, active=None):
    s = f'    <filter id="filter{i}" out="00:09:59.960">\n'
    for k, v in props.items():
        s += f'      <property name="{k}">{v}</property>\n'
    if active: s += f'      <property name="pattistudio:active">{active[0]:.3f} {active[1]:.3f}</property>\n'
    return s + '    </filter>\n'
def write(name, meta, filters):
    s = HEAD + ''.join(f'    <property name="{k}">{v}</property>\n' for k, v in meta.items())
    s += ''.join(filt(i, *f) if isinstance(f, tuple) else filt(i, f) for i, f in enumerate(filters))
    s += '  </producer>\n</mlt>\n'
    (OUT / f"Patti'studio {name}").write_text(s, encoding='utf-8')
def shake(t0, t1, z, amp, step=1/15, seed=1):
    pts=[(t0, rect(1.0))]; t=t0+step; i=0
    while t < t1 - 1e-6:
        f=1-(t-t0)/(t1-t0); j=math.sin((i+seed)*12.9898+78.233)*43758.5453; r=2*(j-math.floor(j))-1
        pts.append((t, rect(1+(z-1)*f, amp*f*r, -amp*f*r*0.6))); t+=step; i+=1
    pts.append((t1, rect(1.0))); return ';'.join(f"{ts(a)}={b}" for a,b in pts)
mot = lambda r: {"mlt_service": "qtblend", "shotcut:filter": "pattistudioMotionKeys", "rect": r}


def curve(points):
    return " ".join(f"{x:g}/{y:g}" for x, y in points)

write("Thermal Vision", {"pattistudio:keywords": "thermal heat vision infrared predator false color scope look gaming"}, [
    {"mlt_service": "avfilter.eq", "av.saturation": "0", "av.contrast": "1.15", "av.gamma": "1.1"},
    # A heat map: black, deep blue, purple, red, orange, then yellow-white.
    {"mlt_service": "avfilter.curves",
     "av.r": curve([(0, 0), (0.2, 0.1), (0.4, 0.55), (0.6, 0.95), (0.8, 1), (1, 1)]),
     "av.g": curve([(0, 0), (0.2, 0), (0.4, 0), (0.6, 0.15), (0.8, 0.6), (1, 1)]),
     "av.b": curve([(0, 0.05), (0.2, 0.55), (0.4, 0.6), (0.6, 0.1), (0.8, 0), (1, 0.85)])},
    {"mlt_service": "grain", "noise": "10", "contrast": "100", "brightness": "100"},
])
write("Vaporwave", {"pattistudio:keywords": "vaporwave synthwave retro pink cyan purple 80s aesthetic look color grade"}, [
    {"mlt_service": "lift_gamma_gain", "lift_r": "0.06", "lift_g": "0.0", "lift_b": "0.09", "gamma_r": "1.1", "gamma_g": "0.92", "gamma_b": "1.12",
     "gain_r": "1.15", "gain_g": "0.95", "gain_b": "1.15", "shotcut:filter_version": "1"},
    {"mlt_service": "avfilter.eq", "av.saturation": "1.3", "av.contrast": "0.95"},
    {"mlt_service": "avfilter.rgbashift", "av.rh": "-3", "av.bh": "3"},
    {"mlt_service": "vignette", "radius": "0.65", "smooth": "1.0", "opacity": "0.45", "mode": "1"},
])
write("Horror", {"pattistudio:keywords": "horror scary dark creepy desaturated green shadows survival look color grade"}, [
    {"mlt_service": "avfilter.eq", "av.saturation": "0.35", "av.contrast": "1.3", "av.brightness": "-0.05"},
    {"mlt_service": "lift_gamma_gain", "lift_r": "0.0", "lift_g": "0.02", "lift_b": "0.01", "gamma_r": "0.9", "gamma_g": "1.0", "gamma_b": "0.95",
     "gain_r": "0.92", "gain_g": "1.02", "gain_b": "0.95", "shotcut:filter_version": "1"},
    {"mlt_service": "grain", "noise": "22", "contrast": "100", "brightness": "100"},
    {"mlt_service": "vignette", "radius": "0.45", "smooth": "0.8", "opacity": "0.05", "mode": "1"},
])
write("Level Up", {"pattistudio:keywords": "level up rank up gold flash glow upgrade promotion reward gaming", "pattistudio:anchor": "playhead", "pattistudio:lead": "0.1"}, [
    ({"mlt_service": "avfilter.eq", "av.gamma_r": keys([(0, 1), (0.1, 1.4), (0.8, 1)]), "av.gamma_g": keys([(0, 1), (0.1, 1.25), (0.8, 1)]),
      "av.gamma_b": keys([(0, 1), (0.1, 0.7), (0.8, 1)]), "av.brightness": keys([(0, 0), (0.1, 0.2), (0.5, 0.03), (0.8, 0)]),
      "av.saturation": keys([(0, 1), (0.1, 1.3), (0.8, 1)])}, (0, 0.8)),
    (mot(keys([(0, rect(1)), (0.1, rect(1.08)), (0.8, rect(1))], '~')), (0, 0.8)),
])
write("Headshot", {"pattistudio:keywords": "headshot one tap sniper red flash punch zoom shake kill impact gaming", "pattistudio:anchor": "playhead", "pattistudio:lead": "0.08", "pattistudio:sound": "sounds/Impact Hit.flac"}, [
    ({"mlt_service": "avfilter.eq", "av.gamma_r": keys([(0, 1), (0.1, 1.8), (0.4, 1)]), "av.gamma_g": keys([(0, 1), (0.1, 0.7), (0.4, 1)]),
      "av.gamma_b": keys([(0, 1), (0.1, 0.7), (0.4, 1)]), "av.contrast": keys([(0, 1), (0.1, 1.3), (0.4, 1)])}, (0, 0.4)),
    ({"mlt_service": "avfilter.rgbashift", "av.rh": keys([(0, 0), (0.1, 14), (0.3, 0)]), "av.bh": keys([(0, 0), (0.1, -14), (0.3, 0)])}, (0, 0.3)),
    # The shake holds still until the hit; it is keyed from 0 like the other
    # filters so the limited range starts on the same frame (MLT 7.42 on
    # Windows drew the frame before a later first key differently), and its
    # keys sit on whole frames (0.1 s steps) so clock and frame keys agree.
    (mot(f"{ts(0)}={rect(1.0)};" + shake(0.1, 0.5, 1.16, 4.5, step=0.1, seed=7)), (0, 0.5)),
])
write("Respawn", {"pattistudio:keywords": "respawn revive back in game fade from white desaturate return gaming"}, [
    ({"mlt_service": "avfilter.eq", "av.brightness": keys([(0, 0.6), (0.5, 0.05), (0.9, 0)]), "av.saturation": keys([(0, 0), (0.5, 0.4), (0.9, 1)])}, (0, 0.9)),
    (mot(keys([(0, rect(1.1)), (0.9, rect(1))], '~')), (0, 0.9)),
])
