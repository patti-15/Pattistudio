#!/usr/bin/env python3
"""Export format checks for Patti'studio (RENDER-002).

Renders a 1 s 1080p60 clip with tone through MLT (`melt`) into each export
format from the design (H.264, H.265, AV1, MOV ProRes, WebM VP9, MOV with
alpha, GIF, MP3, WAV, PNG sequence) and verifies every output with ffprobe:
codec, stream presence, size, and (for alpha) pixel format.

A format whose encoder is missing from the FFmpeg build is a FAIL, because the
design lists it as supported. Usage:
    python3 tests/engine/test_export_formats.py [--melt melt] [--ffmpeg ffmpeg]
        [--ffprobe ffprobe] [--workdir DIR]
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile

# name, output file, consumer properties, expected {video codec, audio codec, alpha}
FORMATS = [
    ("H.264 MP4", "h264.mp4", ["vcodec=libx264", "crf=23", "preset=veryfast", "acodec=aac"],
     {"v": "h264", "a": "aac"}),
    ("H.265 MP4", "h265.mp4", ["vcodec=libx265", "crf=28", "preset=veryfast", "acodec=aac",
                               "vtag=hvc1"], {"v": "hevc", "a": "aac"}),
    ("AV1 MP4", "av1.mp4", ["vcodec=libsvtav1", "crf=40", "preset=10", "acodec=aac"],
     {"v": "av1", "a": "aac"}),
    ("ProRes MOV", "prores.mov", ["vcodec=prores_ks", "vprofile=2", "acodec=pcm_s16le"],
     {"v": "prores", "a": "pcm_s16le"}),
    ("WebM VP9", "vp9.webm", ["vcodec=libvpx-vp9", "crf=35", "vb=0", "deadline=realtime",
                              "cpu-used=8", "acodec=libopus"], {"v": "vp9", "a": "opus"}),
    ("MOV with alpha (ProRes 4444)", "alpha.mov",
     ["vcodec=prores_ks", "vprofile=4", "pix_fmt=yuva444p10le", "mlt_image_format=rgba",
      "acodec=pcm_s16le"], {"v": "prores", "a": "pcm_s16le", "alpha": True}),
    ("GIF", "anim.gif", ["vcodec=gif", "an=1", "width=480", "height=270", "r=15"],
     {"v": "gif", "size": (480, 270)}),
    ("MP3", "audio.mp3", ["vn=1", "acodec=libmp3lame", "ab=192k"], {"a": "mp3"}),
    ("WAV", "audio.wav", ["vn=1", "acodec=pcm_s16le"], {"a": "pcm_s16le"}),
    ("PNG sequence", "png/frame-%05d.png", ["vcodec=png", "an=1"], {"v": "png", "seq": 60}),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--ffprobe", default="ffprobe")
    ap.add_argument("--workdir")
    a = ap.parse_args()
    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-formats-")
    os.makedirs(os.path.join(d, "png"), exist_ok=True)
    src = os.path.join(d, "src.mp4")
    subprocess.run([a.ffmpeg, "-loglevel", "error", "-y",
                    "-f", "lavfi", "-i", "testsrc2=s=1920x1080:r=60:d=1",
                    "-f", "lavfi", "-i", "sine=f=440:d=1",
                    "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest", src],
                   check=True)
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg, flush=True)
        if not cond:
            failures.append(msg)

    for name, fname, props, exp in FORMATS:
        out = os.path.join(d, fname)
        try:
            subprocess.run([a.melt, "-quiet", "-profile", "atsc_1080p_60", src,
                            "-consumer", "avformat:" + out, *props,
                            "real_time=-2", "terminate_on_pause=1"],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                           timeout=300)
        except subprocess.CalledProcessError as e:
            check(False, f"[{name}] melt render (exit {e.returncode})")
            continue
        except subprocess.TimeoutExpired:
            check(False, f"[{name}] melt render timed out after 300 s")
            continue
        if exp.get("seq"):
            n = len(glob.glob(os.path.join(d, "png", "frame-*.png")))
            check(n == exp["seq"], f"[{name}] {n} PNG files (expected {exp['seq']})")
            out = os.path.join(d, "png", "frame-00001.png")
        if not os.path.exists(out) or os.path.getsize(out) == 0:
            check(False, f"[{name}] output file written")
            continue
        info = json.loads(subprocess.run(
            [a.ffprobe, "-v", "error", "-show_streams", "-of", "json", out],
            capture_output=True, text=True).stdout or "{}")
        streams = info.get("streams", [])
        v = next((s for s in streams if s["codec_type"] == "video"), None)
        au = next((s for s in streams if s["codec_type"] == "audio"), None)
        ok, detail = True, []
        if "v" in exp:
            ok &= bool(v) and v["codec_name"] == exp["v"]
            detail.append(f"video={v['codec_name'] if v else None}")
            want = exp.get("size", (1920, 1080))
            if v:
                ok &= (v["width"], v["height"]) == want
                detail.append(f"{v['width']}x{v['height']}")
        else:
            ok &= v is None
        if "a" in exp:
            ok &= bool(au) and au["codec_name"] == exp["a"]
            detail.append(f"audio={au['codec_name'] if au else None}")
        if exp.get("alpha") and v:
            ok &= "a" in v.get("pix_fmt", "")[:5] or v.get("pix_fmt", "").startswith("yuva")
            detail.append(f"pix_fmt={v.get('pix_fmt')}")
        check(ok, f"[{name}] " + ", ".join(detail) + f", {os.path.getsize(out)} bytes")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
