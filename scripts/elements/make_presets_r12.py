#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Night Vision, Cyberpunk, Retro Arcade, Heal Pulse, Shield Hit
and Kill Confirm presets into app/filter-sets.

    python3 scripts/elements/make_presets_r12.py app/filter-sets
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

write("Night Vision", {"pattistudio:keywords": "night vision green military scope stealth spy look color grade gaming"}, [
    {"mlt_service": "avfilter.eq", "av.saturation": "0", "av.contrast": "1.25", "av.brightness": "0.06", "av.gamma": "1.25"},
    {"mlt_service": "lift_gamma_gain", "lift_r": "0.0", "lift_g": "0.03", "lift_b": "0.0", "gamma_r": "0.8", "gamma_g": "1.12", "gamma_b": "0.8",
     "gain_r": "0.55", "gain_g": "1.2", "gain_b": "0.5", "shotcut:filter_version": "1"},
    {"mlt_service": "grain", "noise": "28", "contrast": "100", "brightness": "100"},
    {"mlt_service": "vignette", "radius": "0.55", "smooth": "0.9", "opacity": "0.1", "mode": "1"},
])
write("Cyberpunk", {"pattistudio:keywords": "cyberpunk neon magenta teal city night futuristic look color grade"}, [
    {"mlt_service": "lift_gamma_gain", "lift_r": "0.03", "lift_g": "0.0", "lift_b": "0.07", "gamma_r": "1.04", "gamma_g": "0.94", "gamma_b": "1.08",
     "gain_r": "1.12", "gain_g": "0.92", "gain_b": "1.18", "shotcut:filter_version": "1"},
    {"mlt_service": "avfilter.eq", "av.saturation": "1.35", "av.contrast": "1.12"},
    {"mlt_service": "vignette", "radius": "0.6", "smooth": "1.1", "opacity": "0.35", "mode": "1"},
])
write("Retro Arcade", {"pattistudio:keywords": "retro arcade pixel 8bit 16bit scanlines crt game look"}, [
    {"mlt_service": "frei0r.pixeliz0r", "shotcut:filter": "frei0r.pixeliz0r", "0": "0.004", "1": "0.004"},
    {"mlt_service": "avfilter.eq", "av.saturation": "1.45", "av.contrast": "1.15"},
    {"mlt_service": "frei0r.scanline0r", "shotcut:filter": "scanlines"},
    {"mlt_service": "vignette", "radius": "0.62", "smooth": "1.0", "opacity": "0.4", "mode": "1"},
])
write("Heal Pulse", {"pattistudio:keywords": "heal health regen green pulse buff support gaming", "pattistudio:anchor": "playhead", "pattistudio:lead": "0.05"}, [
    ({"mlt_service": "avfilter.eq", "av.gamma_g": keys([(0, 1), (0.15, 1.45), (0.4, 1.15), (0.6, 1.4), (0.9, 1)]),
      "av.gamma_r": keys([(0, 1), (0.15, 0.85), (0.4, 0.95), (0.6, 0.88), (0.9, 1)]),
      "av.brightness": keys([(0, 0), (0.15, 0.06), (0.9, 0)])}, (0, 0.9)),
    (mot(keys([(0, rect(1)), (0.15, rect(1.04)), (0.4, rect(1.01)), (0.6, rect(1.03)), (0.9, rect(1))], '~')), (0, 0.9)),
])
write("Shield Hit", {"pattistudio:keywords": "shield block armor hit blue flash shake impact gaming", "pattistudio:anchor": "playhead", "pattistudio:lead": "0.08", "pattistudio:sound": "sounds/Impact Hit.flac"}, [
    ({"mlt_service": "avfilter.eq", "av.gamma_b": keys([(0.067, 1), (0.1, 1.9), (0.45, 1)]), "av.gamma_r": keys([(0.067, 1), (0.1, 0.7), (0.45, 1)]),
      "av.brightness": keys([(0.067, 0), (0.1, 0.12), (0.3, 0)])}, (0.067, 0.45)),
    ({"mlt_service": "avfilter.rgbashift", "av.bh": keys([(0.067, 0), (0.1, 12), (0.4, 0)]), "av.rh": keys([(0.067, 0), (0.1, -8), (0.4, 0)])}, (0.067, 0.4)),
    (mot(shake(0.067, 0.45, 1.05, 3.5, seed=3)), (0.067, 0.45)),
])
write("Kill Confirm", {"pattistudio:keywords": "kill confirm elimination headshot frag punch desaturate impact gaming", "pattistudio:anchor": "playhead", "pattistudio:lead": "0.1", "pattistudio:sound": "sounds/Impact Hit.flac"}, [
    ({"mlt_service": "avfilter.eq", "av.saturation": keys([(0, 1), (0.1, 0.15), (0.7, 0.15), (1.0, 1)]),
      "av.contrast": keys([(0, 1), (0.1, 1.45), (0.7, 1.3), (1.0, 1)])}, (0, 1.0)),
    ({"mlt_service": "avfilter.rgbashift", "av.rh": keys([(0, 0), (0.1, 10), (0.35, 0)]), "av.bh": keys([(0, 0), (0.1, -10), (0.35, 0)])}, (0, 0.35)),
    (mot(keys([(0, rect(1)), (0.1, rect(1.14)), (0.7, rect(1.1)), (1.0, rect(1))], '~')), (0, 1.0)),
])
