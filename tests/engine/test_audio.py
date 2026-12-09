#!/usr/bin/env python3
"""Audio processing checks for Patti'studio (AUDIO-001).

Renders a 6 s 440 Hz tone (about -23 dBFS peak) through MLT (`melt`) with the
audio filters the app uses, then measures the result with FFmpeg:

* Volume -6 dB       (`volume level=-6`)          RMS drops 6 dB +/- 0.5
* Fade in            (`volume` level keyframes)   first 0.1 s much quieter than 2-3 s
* Fade out           (`volume` level keyframes)   last 0.1 s much quieter than 2-3 s
* Normalize          (`dynamic_loudness` -14 LUFS) integrated loudness within 2 LU of -14
* Peak Limiter       (`avfilter.alimiter`, +20 dB in, limit -6 dB) true peak <= -5.5 dBFS

Usage: python3 tests/engine/test_audio.py [--melt melt] [--ffmpeg ffmpeg] [--workdir DIR]
"""
import argparse
import glob
import os
import xml.etree.ElementTree as ET
import re
import shutil
import subprocess
import sys
import tempfile

FPS = 60


def render(melt, src, out, filters):
    cmd = [melt, "-quiet", "-profile", "atsc_1080p_60", src]
    for f in filters:
        cmd += ["-attach-cut", *f, "in=0", f"out={6 * FPS - 1}"]
    cmd += ["-consumer", "avformat:" + out, "vn=1", "acodec=pcm_s16le", "ar=48000",
            "real_time=-2", "terminate_on_pause=1"]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def astats(ffmpeg, path, start=None, dur=None):
    cmd = [ffmpeg, "-hide_banner", "-nostats"]
    if start is not None:
        cmd += ["-ss", str(start), "-t", str(dur)]
    cmd += ["-i", path, "-af", "astats=measure_overall=RMS_level+Peak_level:measure_perchannel=none",
            "-f", "null", "-"]
    err = subprocess.run(cmd, capture_output=True, text=True).stderr
    rms = float(re.findall(r"RMS level dB: (-?[\d.]+|-inf)", err)[-1].replace("-inf", "-200"))
    peak = float(re.findall(r"Peak level dB: (-?[\d.]+|-inf)", err)[-1].replace("-inf", "-200"))
    return rms, peak


def band_rms(ffmpeg, path, band, start=2, dur=1):
    """RMS (dBFS) of `path` after the FFmpeg filter chain `band`."""
    err = subprocess.run([ffmpeg, "-hide_banner", "-nostats", "-ss", str(start), "-t", str(dur),
                          "-i", path, "-af", band + ",astats=measure_overall=RMS_level:measure_perchannel=none",
                          "-f", "null", "-"], capture_output=True, text=True).stderr
    return float(re.findall(r"RMS level dB: (-?[\d.]+|-inf)", err)[-1].replace("-inf", "-200"))


def voice_sets():
    """The "Patti'studio Voice *" filter sets (AUDIO-010) as melt -attach arguments."""
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    result = {}
    for path in sorted(glob.glob(os.path.join(root, "app", "filter-sets", "Patti'studio Voice *"))):
        filters = []
        for f in ET.parse(path).getroot().find("producer").findall("filter"):
            props = {q.get("name"): (q.text or "") for q in f.findall("property")}
            svc = props.pop("mlt_service")
            filters.append([svc] + [f"{k}={v}" for k, v in props.items() if not k.startswith("shotcut:")])
        result[os.path.basename(path).split(" Voice ")[1]] = filters
    return result


def loudness(ffmpeg, path, start=0):
    err = subprocess.run([ffmpeg, "-hide_banner", "-nostats", "-ss", str(start), "-i", path,
                          "-af", "ebur128=peak=true", "-f", "null", "-"],
                         capture_output=True, text=True).stderr
    summary = err[err.rfind("Summary:"):]
    i = float(re.search(r"I:\s+(-?[\d.]+) LUFS", summary).group(1))
    tp = float(re.search(r"Peak:\s+(-?[\d.]+|-inf) dBFS", summary).group(1).replace("-inf", "-200"))
    return i, tp


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--workdir")
    ap.add_argument("--require-ladspa", action="store_true",
                    help="also check the swh LADSPA plugins (compressor, limiter, reverb)")
    a = ap.parse_args()
    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-audio-")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "tone.wav")
    # FFmpeg sine is 1/8 amplitude (-18 dBFS); x0.8 gives about -20 dBFS peak.
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "sine=f=440:d=6:sample_rate=48000,volume=0.8", "-ac", "2", src], check=True)
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    def out(name):
        return os.path.join(d, name + ".wav")

    render(a.melt, src, out("plain"), [])
    base_rms, base_peak = astats(a.ffmpeg, out("plain"), 2, 1)
    print(f"      baseline RMS {base_rms:.2f} dBFS, peak {base_peak:.2f} dBFS")

    render(a.melt, src, out("vol"), [["volume", "level=-6"]])
    rms, _ = astats(a.ffmpeg, out("vol"), 2, 1)
    check(abs((base_rms - rms) - 6) < 0.5, f"volume -6 dB: RMS change {base_rms - rms:.2f} dB")

    render(a.melt, src, out("fadein"), [["volume", "level=0=-60;60=0"]])
    early, _ = astats(a.ffmpeg, out("fadein"), 0, 0.1)
    mid, _ = astats(a.ffmpeg, out("fadein"), 2, 1)
    check(mid - early > 20 and abs(mid - base_rms) < 0.5,
          f"fade in: first 0.1 s {early:.1f} dB, later {mid:.1f} dB")

    last = 6 * FPS - 1
    render(a.melt, src, out("fadeout"), [["volume", f"level={last - 60}=0;{last}=-60"]])
    late, _ = astats(a.ffmpeg, out("fadeout"), 5.9, 0.1)
    mid, _ = astats(a.ffmpeg, out("fadeout"), 2, 1)
    check(mid - late > 20 and abs(mid - base_rms) < 0.5,
          f"fade out: last 0.1 s {late:.1f} dB, earlier {mid:.1f} dB")

    render(a.melt, src, out("norm"), [["dynamic_loudness", "target_loudness=-14", "window=3"]])
    lufs, _ = loudness(a.ffmpeg, out("norm"), start=3)
    check(abs(lufs - (-14)) < 2, f"normalize to -14 LUFS: measured {lufs:.1f} LUFS (after 3 s window)")

    render(a.melt, src, out("limit"), [["avfilter.alimiter", "av.level_in=10", "av.limit=0.5",
                                        "av.attack=5", "av.release=50", "av.level=0"]])
    _, tp = loudness(a.ffmpeg, out("limit"))
    rms, peak = astats(a.ffmpeg, out("limit"), 2, 1)
    check(tp <= -5.5 and rms > base_rms + 6,
          f"peak limiter (+20 dB in, -6 dB limit): true peak {tp:.2f} dBFS, RMS {rms:.1f} dBFS")

    if a.require_ladspa:
        q = subprocess.run([a.melt, "-query", "filters"], capture_output=True, text=True)
        have = {l.strip()[2:].strip() for l in (q.stdout + q.stderr).splitlines()
                if l.strip().startswith("- ")}
        for svc, label in [("ladspa.1882", "Compressor (SC4)"), ("ladspa.1913", "Limiter"),
                           ("ladspa.1216", "Reverb (GVerb)"), ("ladspa.1197", "Equalizer")]:
            check(svc in have, f"LADSPA {label} ({svc}) available")
        if "ladspa.1913" in have:
            # swh fast lookahead limiter: 0 = input gain dB, 1 = limit dB, 2 = release s.
            render(a.melt, src, out("ladspa_limit"), [["ladspa.1913", "0=20", "1=-6", "2=0.05"]])
            _, tp = loudness(a.ffmpeg, out("ladspa_limit"))
            check(tp <= -5.0, f"LADSPA limiter (+20 dB in, -6 dB limit): true peak {tp:.2f} dBFS")

    if a.require_ladspa:
        # AUDIO-010 voice presets, measured on pink noise (all frequencies present).
        noise = os.path.join(d, "noise.wav")
        subprocess.run([a.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                        "anoisesrc=c=pink:d=6:r=48000:a=0.3", "-ac", "2", noise], check=True)
        render(a.melt, noise, out("noise_plain"), [])
        low = "lowpass=f=120,lowpass=f=120,lowpass=f=120"
        high = "highpass=f=7000,highpass=f=7000,highpass=f=7000"
        mid = "bandpass=f=1000:width_type=q:w=1"
        base = {k: band_rms(a.ffmpeg, out("noise_plain"), v) for k, v in
                (("low", low), ("high", high), ("mid", mid))}
        sets = voice_sets()
        check(set(sets) >= {"Radio", "Telephone", "Underwater", "Robot"},
              f"voice presets found: {', '.join(sorted(sets))}")
        for name, filters in sorted(sets.items()):
            src_for = src if name == "Robot" else noise
            try:
                render(a.melt, src_for, out("voice_" + name), filters)
            except subprocess.CalledProcessError as e:
                check(False, f"voice {name}: melt render (exit {e.returncode})")
                continue
            o = out("voice_" + name)
            if name == "Robot":
                # Pitch down a quarter octave: little energy left at the 440 Hz input tone.
                at440 = band_rms(a.ffmpeg, o, "bandpass=f=440:width_type=q:w=30,bandpass=f=440:width_type=q:w=30")
                ref = band_rms(a.ffmpeg, out("plain"), "bandpass=f=440:width_type=q:w=30,bandpass=f=440:width_type=q:w=30")
                check(ref - at440 > 10, f"voice Robot: 440 Hz tone moved away ({ref - at440:.1f} dB less at 440 Hz)")
                continue
            got = {k: band_rms(a.ffmpeg, o, v) for k, v in (("low", low), ("high", high), ("mid", mid))}
            drop = {k: base[k] - got[k] for k in got}
            info = ", ".join(f"{k} -{drop[k]:.1f} dB" for k in ("low", "mid", "high"))
            if name == "Underwater":
                # The reverb adds level (and its tail varies run to run), so judge
                # the tilt only: highs well below the middle, middle well below the
                # lows, each compared with the dry noise.
                ok = drop["high"] - drop["mid"] > 12 and drop["mid"] - drop["low"] > 10
            else:  # Radio / Telephone: band-limited voice, the middle stays
                ok = drop["low"] > 10 and drop["high"] > 10 and drop["mid"] < 6
            check(ok, f"voice {name}: {info}")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
