#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Comic Book, Underwater, Western and Ultimate Ready presets
into app/filter-sets. Hit keys sit on 0.1 s steps (whole frames at 30 and
60 fps) and every filter is keyed from 0: see the Headshot note in r13.

    python3 scripts/elements/make_presets_r14.py app/filter-sets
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



write("Comic Book", {"pattistudio:keywords": "comic book cartoon ink outline cel shaded pop art look"}, [
    {"mlt_service": "frei0r.cartoon", "shotcut:filter": "frei0r.cartoon", "0": "1", "1": "0.004"},
    {"mlt_service": "avfilter.eq", "av.saturation": "1.5", "av.contrast": "1.15"},
])
write("Underwater", {"pattistudio:keywords": "underwater ocean sea water wave blue green caustics swim look"}, [
    {"mlt_service": "lift_gamma_gain", "lift_r": "0.0", "lift_g": "0.04", "lift_b": "0.07", "gamma_r": "0.75", "gamma_g": "1.05", "gamma_b": "1.15",
     "gain_r": "0.7", "gain_g": "1.0", "gain_b": "1.12", "shotcut:filter_version": "1"},
    {"mlt_service": "frei0r.distort0r", "0": "0.08", "1": "0.003", "2": "1", "3": "0.02"},
    {"mlt_service": "vignette", "radius": "0.6", "smooth": "1.0", "opacity": "0.4", "mode": "1"},
])
write("Western", {"pattistudio:keywords": "western desert sepia dusty old warm cowboy wild west look color grade"}, [
    {"mlt_service": "avfilter.eq", "av.saturation": "0.55", "av.contrast": "1.2"},
    {"mlt_service": "lift_gamma_gain", "lift_r": "0.04", "lift_g": "0.02", "lift_b": "0.0", "gamma_r": "1.1", "gamma_g": "1.0", "gamma_b": "0.82",
     "gain_r": "1.12", "gain_g": "1.0", "gain_b": "0.78", "shotcut:filter_version": "1"},
    {"mlt_service": "grain", "noise": "14", "contrast": "100", "brightness": "100"},
    {"mlt_service": "vignette", "radius": "0.55", "smooth": "0.9", "opacity": "0.25", "mode": "1"},
])
write("Ultimate Ready", {"pattistudio:keywords": "ultimate ready super ability charge energy purple blue pulse hero gaming", "pattistudio:anchor": "playhead", "pattistudio:lead": "0.1"}, [
    ({"mlt_service": "avfilter.eq", "av.gamma_b": keys([(0, 1), (0.2, 1.7), (0.5, 1.3), (0.7, 1.6), (1.0, 1)]),
      "av.gamma_r": keys([(0, 1), (0.2, 1.25), (0.5, 1.1), (0.7, 1.2), (1.0, 1)]),
      "av.gamma_g": keys([(0, 1), (0.2, 0.8), (0.5, 0.92), (0.7, 0.85), (1.0, 1)]),
      "av.brightness": keys([(0, 0), (0.2, 0.08), (1.0, 0)])}, (0, 1.0)),
    ({"mlt_service": "avfilter.rgbashift", "av.rh": keys([(0, 0), (0.2, 6), (0.5, 0)]), "av.bh": keys([(0, 0), (0.2, -6), (0.5, 0)])}, (0, 0.5)),
    (mot(keys([(0, rect(1)), (0.2, rect(1.06)), (0.5, rect(1.02)), (0.7, rect(1.05)), (1.0, rect(1))], '~')), (0, 1.0)),
])
