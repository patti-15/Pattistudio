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


# ---- Seeker pack (How Good Is It? - Seeker brief) ------------------------


class Band:
    """A band-pass filter (RBJ biquad) whose centre can move every sample."""

    def __init__(self, q):
        self.q, self.x1, self.x2, self.y1, self.y2 = q, 0.0, 0.0, 0.0, 0.0

    def __call__(self, x, freq):
        w = 2 * math.pi * min(freq, RATE * 0.45) / RATE
        alpha = math.sin(w) / (2 * self.q)
        b0, a0, a1, a2 = alpha, 1 + alpha, -2 * math.cos(w), 1 - alpha
        y = (b0 * x - b0 * self.x2 - a1 * self.y1 - a2 * self.y2) / a0
        self.x2, self.x1, self.y2, self.y1 = self.x1, x, self.y1, y
        return y


def heartbeat():
    """One heartbeat, lub-dub: two deep, soft thumps (tension, low HP)."""
    n = int(RATE * 1.0)
    out = []
    for i in range(n):
        t = i / RATE
        s = 0.0
        for start, f0, amp in ((0.0, 62, 1.0), (0.26, 54, 0.75)):
            u = t - start
            if u < 0:
                continue
            f = f0 * (1 + 0.6 * math.exp(-u / 0.02))
            s += amp * math.sin(2 * math.pi * f * u) * env(u, 0.006, 0.075)
        out.append(math.tanh(1.6 * s))
    return out


def reverse_whoosh():
    """Air that swells toward the end and stops dead: a reverse whoosh for
    vanishing into stealth or into a cut."""
    rnd = random.Random(21)
    n = int(RATE * 0.9)
    band, out = Band(1.4), []
    for i in range(n):
        t = i / RATE
        u = t / 0.9
        swell = u ** 3.2 * min(1.0, (0.9 - t) / 0.012)
        out.append(band(rnd.uniform(-1, 1), 250 + 2600 * u ** 2) * swell * 3.0)
    return out


def dagger_swish():
    """A fast blade swish and a short bright ring of steel."""
    rnd = random.Random(33)
    n = int(RATE * 0.7)
    band, out = Band(2.2), []
    partials = ((2350, 0.5, 0.22), (3710, 0.35, 0.16), (5230, 0.25, 0.1), (6920, 0.15, 0.07))
    for i in range(n):
        t = i / RATE
        swish = 0.0
        if t < 0.2:
            u = t / 0.2
            swish = band(rnd.uniform(-1, 1), 5200 - 3800 * u) * math.sin(math.pi * u) ** 2 * 2.4
        ring = 0.0
        if t >= 0.09:
            u = t - 0.09
            ring = sum(a * math.sin(2 * math.pi * f * u) * math.exp(-u / d) for f, a, d in partials)
            ring *= min(1.0, u / 0.002)
        out.append(swish + 0.55 * ring)
    return out


def deep_impact():
    """A very low, saturated hit for a critical strike or the last blow."""
    rnd = random.Random(41)
    n = int(RATE * 1.4)
    out, phase, lp = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 28 + 62 * math.exp(-t / 0.09)
        phase += 2 * math.pi * f / RATE
        sub = math.sin(phase) * env(t, 0.003, 0.42)
        lp += 0.08 * (rnd.uniform(-1, 1) - lp)
        crunch = lp * 3.0 * env(t, 0.001, 0.06)
        out.append(math.tanh(2.2 * (sub + crunch)))
    return out


def target_lock():
    """Two quick beeps and a higher one: a target is locked."""
    n = int(RATE * 0.45)
    out = []
    for i in range(n):
        t = i / RATE
        s = 0.0
        for start, f, length in ((0.0, 1760, 0.055), (0.11, 1760, 0.055), (0.22, 2349, 0.16)):
            u = t - start
            if 0 <= u < length:
                edge = min(1.0, u / 0.003, (length - u) / 0.01)
                s += edge * (math.sin(2 * math.pi * f * u) + 0.3 * math.sin(6 * math.pi * f * u))
        out.append(s)
    return out


def magic_sweep():
    """A shimmering upward sweep with sparkles, for a skill going off."""
    rnd = random.Random(55)
    n = int(RATE * 1.2)
    sparks = [(rnd.uniform(0.05, 1.0), rnd.uniform(2500, 6000)) for _ in range(26)]
    out, phases = [], [0.0, 0.0, 0.0]
    for i in range(n):
        t = i / RATE
        u = t / 1.2
        amp = min(1.0, t / 0.15) * (1 - u) ** 1.5
        s = 0.0
        for k, ratio in enumerate((1.0, 1.5, 2.01)):
            phases[k] += 2 * math.pi * (500 + 1400 * u ** 0.7) * ratio / RATE
            s += math.sin(phases[k]) / (k + 1)
        s *= amp * (0.75 + 0.25 * math.sin(2 * math.pi * 11 * t))
        for start, f in sparks:
            v = t - start
            if 0 <= v < 0.08:
                s += 0.18 * math.sin(2 * math.pi * f * v) * math.exp(-v / 0.02)
        out.append(s)
    return out


def ui_click():
    """A soft, short interface click (site buttons, menu picks)."""
    rnd = random.Random(61)
    n = int(RATE * 0.06)
    out, lp = [], 0.0
    for i in range(n):
        t = i / RATE
        lp += 0.5 * (rnd.uniform(-1, 1) - lp)
        out.append(0.5 * lp * env(t, 0.0005, 0.004) + math.sin(2 * math.pi * 2900 * t) * env(t, 0.0008, 0.009))
    return out


def tone_sweep(f0, f1, bright):
    n = int(RATE * 0.55)
    out, phase = [], 0.0
    for i in range(n):
        t = i / RATE
        u = t / 0.55
        f = f0 * (f1 / f0) ** (u ** 0.8)
        phase += 2 * math.pi * f / RATE
        amp = min(1.0, t / 0.02) * (1 - u) ** 1.2
        s = math.sin(phase) + bright * 0.35 * math.sin(2 * phase) + 0.18 * math.sin(3 * phase)
        out.append(s * amp)
    return out


def rise_tone():
    """A rising tone: a stat goes up."""
    return tone_sweep(440, 990, 1.0)


def fall_tone():
    """A falling tone: a stat goes down."""
    return tone_sweep(620, 260, 0.3)


def shadow_whisper():
    """A breathy, wordless whisper in three puffs, for slipping into stealth."""
    rnd = random.Random(71)
    n = int(RATE * 1.1)
    bands = (Band(3.0), Band(4.0))
    out = []
    for i in range(n):
        t = i / RATE
        puff = 0.0
        for start, length in ((0.0, 0.28), (0.32, 0.22), (0.58, 0.45)):
            u = t - start
            if 0 <= u < length:
                puff = max(puff, math.sin(math.pi * u / length) ** 1.5)
        x = rnd.uniform(-1, 1)
        drift = 1 + 0.15 * math.sin(2 * math.pi * 1.7 * t)
        s = bands[0](x, 2300 * drift) + 0.6 * bands[1](x, 4200 * drift)
        out.append(s * puff * 2.5)
    return out


SOUNDS = {
    "Hit Marker": hit_marker,
    "Trailer Boom": trailer_boom,
    "Riser": riser,
    "Impact Hit": impact_hit,
    "Critical Ding": critical_ding,
    "Rewind": rewind,
    "Slow Down": slow_down,
    "Heartbeat": heartbeat,
    "Reverse Whoosh": reverse_whoosh,
    "Dagger Swish": dagger_swish,
    "Deep Impact": deep_impact,
    "Target Lock": target_lock,
    "Magic Sweep": magic_sweep,
    "UI Click": ui_click,
    "Rise Tone": rise_tone,
    "Fall Tone": fall_tone,
    "Shadow Whisper": shadow_whisper,
}


# Steady tones sound louder than hits at the same peak: these are written lower.
GAIN = {"Target Lock": 0.5, "Rise Tone": 0.65, "Fall Tone": 0.65, "UI Click": 0.8}


def write(samples, path, ffmpeg, gain=1.0):
    peak = max(abs(s) for s in samples) or 1.0
    data = b"".join(struct.pack("<h", int(32767 * 0.89 * gain * s / peak)) for s in samples)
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
    ap.add_argument("--only", nargs="*", help="write only these sounds")
    args = ap.parse_args()
    for name, fn in SOUNDS.items():
        if args.only and name not in args.only:
            continue
        path = os.path.join(args.out, name + ".flac")
        write(fn(), path, args.ffmpeg, GAIN.get(name, 1.0))
        print("wrote", path)


if __name__ == "__main__":
    main()
