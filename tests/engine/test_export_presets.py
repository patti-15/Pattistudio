#!/usr/bin/env python3
"""Export preset checks for Patti'studio (RENDER-001).

Reads the built-in Patti'studio export presets from
`app/src/docks/encodedock.cpp` (single source of truth), then for each preset:

* checks that the FFmpeg build has the video and audio encoders it names;
* for CPU presets, renders a 2 s 1080p60 clip through MLT (`melt`) with the
  preset's properties and verifies codec, size, frame rate and audio with
  ffprobe;
* hardware (NVENC, Quick Sync, AMF) presets are only rendered when --gpu is given, because CI
  machines have no GPU encoder. Without --gpu they are reported as SKIP, never
  as PASS.

Usage:
    python3 tests/engine/test_export_presets.py [--melt melt] [--ffmpeg ffmpeg]
        [--ffprobe ffprobe] [--workdir DIR] [--gpu]

Exit code 0 = no failures.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "app", "src", "docks", "encodedock.cpp")
EXPECTED_CODEC = {"libx264": "h264", "h264_nvenc": "h264", "hevc_nvenc": "hevc",
                  "h264_qsv": "h264", "h264_amf": "h264"}


def load_presets():
    text = open(SOURCE, encoding="utf-8").read()
    block = text[text.index("kPattistudioPresets[] = {"):]
    block = block[:block.index("};")]
    presets = []
    for m in re.finditer(r'\{"([a-z0-9-]+)",(.*?)\},', block, re.S):
        pid, body = m.group(1), m.group(2)
        # The properties are the last group of adjacent C string literals.
        literals = re.findall(r'"((?:[^"\\]|\\.)*)"', body.split("),")[-1])
        props = "".join(literals).replace("\\n", "\n")
        kv = dict(line.split("=", 1) for line in props.splitlines() if "=" in line)
        presets.append((pid, kv))
    return presets


def encoders(ffmpeg):
    out = subprocess.run([ffmpeg, "-hide_banner", "-encoders"], check=True,
                         capture_output=True, text=True).stdout
    return {line.split()[1] for line in out.splitlines()
            if len(line.split()) > 1 and len(line.split()[0]) == 6}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--ffprobe", default="ffprobe")
    ap.add_argument("--workdir")
    ap.add_argument("--gpu", action="store_true", help="also render NVENC presets")
    a = ap.parse_args()

    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-presets-")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "src.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y",
                    "-f", "lavfi", "-i", "testsrc2=s=1920x1080:r=60:d=2",
                    "-f", "lavfi", "-i", "sine=f=440:d=2",
                    "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest", src],
                   check=True)

    presets = load_presets()
    have = encoders(a.ffmpeg)
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    check(len(presets) >= 4, f"found {len(presets)} Patti'studio presets in encodedock.cpp")
    for pid, kv in presets:
        vcodec, acodec = kv.get("vcodec"), kv.get("acodec")
        check(vcodec in have, f"[{pid}] FFmpeg has video encoder {vcodec}")
        check(acodec in have, f"[{pid}] FFmpeg has audio encoder {acodec}")
        if vcodec.endswith(("_nvenc", "_qsv", "_amf")) and not a.gpu:
            print(f"SKIP [{pid}] render not run (needs a graphics card encoder; use --gpu)")
            continue
        out = os.path.join(d, f"{pid}.{kv.get('meta.preset.extension', 'mp4')}")
        props = [f"{k}={v}" for k, v in kv.items() if not k.startswith("meta.")]
        try:
            subprocess.run([a.melt, "-quiet", "-profile", "atsc_1080p_60", src,
                            "-consumer", "avformat:" + out, *props,
                            "real_time=-2", "terminate_on_pause=1"],
                           check=True, stdout=subprocess.DEVNULL)
        except subprocess.CalledProcessError as e:
            check(False, f"[{pid}] melt render (exit {e.returncode})")
            continue
        info = json.loads(subprocess.run(
            [a.ffprobe, "-v", "error", "-show_streams", "-of", "json", out],
            check=True, capture_output=True, text=True).stdout)
        v = next(s for s in info["streams"] if s["codec_type"] == "video")
        au = [s for s in info["streams"] if s["codec_type"] == "audio"]
        check(v["codec_name"] == EXPECTED_CODEC.get(vcodec, vcodec),
              f"[{pid}] video codec {v['codec_name']}")
        check((v["width"], v["height"]) == (1920, 1080),
              f"[{pid}] size {v['width']}x{v['height']}")
        check(v["r_frame_rate"] == "60/1", f"[{pid}] frame rate {v['r_frame_rate']}")
        check(len(au) == 1 and au[0]["codec_name"] == "aac" and au[0]["sample_rate"] == "48000",
              f"[{pid}] AAC 48 kHz audio")
        print(f"      [{pid}] {os.path.getsize(out)} bytes")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
