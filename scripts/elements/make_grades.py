#!/usr/bin/env python3
"""Writes the Patti'studio color grade looks into app/filter-sets/.

Teal & Orange, Bleach Bypass, Cold Blue, Golden Hour, Faded Matte and a
2.39:1 Letterbox, built from Color Grading (lift / gamma / gain),
saturation, glow, vignette and crop bars, so every part stays editable.

    python3 scripts/elements/make_grades.py
"""
from make_looks import grade, write


def sat(value):
    # frei0r saturat0r: 0.125 is unchanged, lower is less color.
    return ('frei0r.saturat0r', {'0': value})


def vignette(opacity, radius=0.6):
    return ('vignette', {'radius': radius, 'smooth': 1.0, 'opacity': opacity, 'mode': 1})


def main():
    write('Teal & Orange', [
        grade((0.0, 0.03, 0.06), (1.0, 1.0, 1.03), (1.12, 1.0, 0.86)),
        sat(0.14),
        vignette(0.3),
    ], 'teal orange blockbuster cinematic color grade movie look')
    write('Bleach Bypass', [
        grade((0.0, 0.0, 0.0), (0.9, 0.9, 0.9), (1.12, 1.12, 1.12)),
        sat(0.06),
        vignette(0.25),
    ], 'bleach bypass gritty desaturated contrast war movie color grade')
    write('Cold Blue', [
        grade((0.0, 0.01, 0.05), (0.98, 1.0, 1.05), (0.9, 1.0, 1.14)),
        sat(0.1),
    ], 'cold blue night winter moody thriller color grade')
    write('Golden Hour', [
        grade((0.04, 0.02, 0.0), (1.04, 1.0, 0.96), (1.12, 1.04, 0.85)),
        sat(0.14),
        ('frei0r.glow', {'0': 0.2}),
    ], 'golden hour warm sunset summer color grade')
    write('Faded Matte', [
        grade((0.09, 0.09, 0.1), (1.04, 1.04, 1.04), (0.94, 0.94, 0.95)),
        sat(0.1),
    ], 'faded matte film vintage lifted blacks aesthetic color grade')
    # 2.39:1 inside 16:9: the picture is 16/9 / 2.39 = 74.4 % high.
    write('Letterbox 2.39', [
        ('qtcrop', {'rect': '0 12.8% 100% 74.4%', 'color': '#ff000000', 'radius': 0,
                    'shotcut:filter': 'pattistudioBars'}),
    ], 'letterbox 2.39 cinemascope bars widescreen cinematic movie')


if __name__ == '__main__':
    main()
