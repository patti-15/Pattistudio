#!/usr/bin/env python3
# Copyright (c) 2026 Patti'studio contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthesize Patti'studio's own sound effects for the combined presets.

No samples or third-party recordings: every sound is computed here from sine
waves and seeded noise, then encoded to FLAC with ffmpeg.

    python3 scripts/elements/make_sounds.py --ffmpeg ffmpeg --out app/elements/sounds
"""

import argparse
import math
import os
import random
import struct
import subprocess
import tempfile
import wave

RATE = 48000


def env(t, attack, decay):
    if t < attack:
        return t / attack
    return math.exp(-(t - attack) / decay)


def impact_hit():
    """A heavy hit: a falling low thump, a short noise crack and a ringing body."""
    rnd = random.Random(7)
    n = int(RATE * 0.9)
    out, lp, phase = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 40 + 110 * math.exp(-t / 0.05)
        phase += 2 * math.pi * f / RATE
        thump = math.sin(phase) * env(t, 0.002, 0.18)
        noise = rnd.uniform(-1, 1)
        lp += 0.35 * (noise - lp)
        crack = lp * env(t, 0.001, 0.035)
        body = math.sin(2 * math.pi * 230 * t) * 0.25 * env(t, 0.004, 0.09)
        out.append(0.9 * thump + 0.7 * crack + body)
    return out


def critical_ding():
    """A bright metallic accent for critical hits."""
    n = int(RATE * 1.2)
    out = []
    for i in range(n):
        t = i / RATE
        s = sum(a * math.sin(2 * math.pi * f * t) * math.exp(-t / d)
                for f, a, d in ((1320, 0.5, 0.35), (1980, 0.3, 0.25), (2640, 0.2, 0.15), (3960, 0.1, 0.08)))
        out.append(s * min(1.0, t / 0.003))
    return out


def rewind():
    """A tape-rewind sweep for Freeze & Replay."""
    rnd = random.Random(11)
    n = int(RATE * 0.8)
    out, phase, lp = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 300 + 2200 * (t / 0.8) ** 1.5
        phase += 2 * math.pi * f / RATE
        lp += 0.2 * (rnd.uniform(-1, 1) - lp)
        amp = min(1.0, t / 0.05) * min(1.0, (0.8 - t) / 0.08)
        out.append(amp * (0.45 * math.sin(phase) * (0.6 + 0.4 * math.sin(2 * math.pi * 30 * t)) + 0.5 * lp))
    return out


def slow_down():
    """A pitch-down whoosh for slow motion."""
    rnd = random.Random(5)
    n = int(RATE * 1.0)
    out, phase, lp = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 900 * math.exp(-t / 0.35) + 60
        phase += 2 * math.pi * f / RATE
        lp += 0.08 * (rnd.uniform(-1, 1) - lp)
        amp = min(1.0, t / 0.03) * math.exp(-t / 0.45)
        out.append(amp * (0.6 * math.sin(phase) + 1.2 * lp))
    return out


def trailer_boom():
    """A trailer "braam" hit: a deep sub drop, a noise crack and a long dark
    tail with a slow echo, for beat drops and title slams."""
    rnd = random.Random(23)
    n = int(RATE * 2.6)
    out, lp, lp2, phase, phase2 = [], 0.0, 0.0, 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 32 + 70 * math.exp(-t / 0.08)
        phase += 2 * math.pi * f / RATE
        phase2 += 2 * math.pi * 55 * 1.5 / RATE
        sub = math.sin(phase) * env(t, 0.004, 0.7)
        brass = (math.sin(phase2) + 0.5 * math.sin(2 * phase2)) * 0.22 * env(t, 0.03, 0.9)
        noise = rnd.uniform(-1, 1)
        lp += 0.3 * (noise - lp)
        crack = lp * env(t, 0.001, 0.05)
        lp2 += 0.02 * (noise - lp2)
        rumble = lp2 * 3.0 * env(t, 0.02, 1.1)
        out.append(0.95 * sub + brass + 0.8 * crack + rumble)
    # A slow, dark echo for the tail.
    d = int(RATE * 0.32)
    for i in range(d, n):
        out[i] += 0.35 * out[i - d]
    peak = max(abs(v) for v in out) or 1.0
    return [0.95 * v / peak for v in out]


def riser():
    """A 1 s rising noise-and-tone sweep that ends on the beat (Rumble Build)."""
    rnd = random.Random(31)
    n = int(RATE * 1.0)
    out, phase, lp = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 120 + 1400 * t ** 2
        phase += 2 * math.pi * f / RATE
        lp += (0.05 + 0.5 * t) * (rnd.uniform(-1, 1) - lp)
        amp = t ** 1.6
        out.append(amp * (0.45 * math.sin(phase) + 0.8 * lp))
    return out


def hit_marker():
    """A short metallic tick for the shooter hit marker."""
    rnd = random.Random(41)
    n = int(RATE * 0.12)
    out, hp_prev, hp = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE
        noise = rnd.uniform(-1, 1)
        hp = 0.6 * (hp + noise - hp_prev)  # high-pass: a bright click
        hp_prev = noise
        tone = math.sin(2 * math.pi * 3100 * t) + 0.5 * math.sin(2 * math.pi * 4650 * t)
        out.append(env(t, 0.0005, 0.018) * (0.55 * tone + 0.6 * hp))
    peak = max(abs(v) for v in out) or 1.0
    return [0.9 * v / peak for v in out]


SOUNDS = {
    "Hit Marker": hit_marker,
    "Trailer Boom": trailer_boom,
    "Riser": riser,
    "Impact Hit": impact_hit,
    "Critical Ding": critical_ding,
    "Rewind": rewind,
    "Slow Down": slow_down,
}


def write(samples, path, ffmpeg):
    peak = max(abs(s) for s in samples) or 1.0
    data = b"".join(struct.pack("<h", int(32767 * 0.89 * s / peak)) for s in samples)
    tmp = tempfile.NamedTemporaryFile(suffix=".wav", delete=False)
    tmp.close()
    with wave.open(tmp.name, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data)
    subprocess.run([ffmpeg, "-loglevel", "error", "-y", "-i", tmp.name, "-ac", "2", "-c:a", "flac",
                    "-metadata", "comment=Synthesized by Patti'studio make_sounds.py", path], check=True)
    os.unlink(tmp.name)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "..", "app", "elements", "sounds"))
    args = ap.parse_args()
    for name, fn in SOUNDS.items():
        path = os.path.join(args.out, name + ".flac")
        write(fn(), path, args.ffmpeg)
        print("wrote", path)


if __name__ == "__main__":
    main()
