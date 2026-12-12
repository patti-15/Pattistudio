#!/usr/bin/env python3
"""Engine-level Alpha checks for Patti'studio (TEST-001).

Generates synthetic, license-free media with FFmpeg, renders a multi-track
composition through MLT (`melt`), and verifies the output with ffprobe:

* 1080p60 H.264/AAC MP4 is produced
* exact frame count / duration (trim + dissolve arithmetic)
* audio stream exists and its duration matches video (A/V sync proxy)
* text, PNG overlay, keyframed transform, visual effect and transition are
  accepted by the engine without errors
* source media checksums are unchanged (non-destructive editing)

Usage:
    python3 tests/engine/test_render_pipeline.py [--melt melt] [--ffmpeg ffmpeg]
        [--ffprobe ffprobe] [--workdir DIR]

Exit code 0 = all checks passed.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile

FPS = 60


def run(cmd, **kw):
    print("+", " ".join(cmd), flush=True)
    return subprocess.run(cmd, check=True, **kw)


def md5(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def probe(ffprobe, path):
    out = subprocess.run(
        [ffprobe, "-v", "error", "-count_frames", "-show_streams", "-show_format",
         "-of", "json", path],
        check=True, capture_output=True, text=True).stdout
    return json.loads(out)


def make_media(ffmpeg, d):
    q = [ffmpeg, "-loglevel", "error", "-y"]
    run(q + ["-f", "lavfi", "-i", f"testsrc2=s=1920x1080:r={FPS}:d=6",
             "-f", "lavfi", "-i", "sine=f=440:d=6",
             "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest",
             os.path.join(d, "clipA.mp4")])
    run(q + ["-f", "lavfi", "-i", f"testsrc=s=1280x720:r=30:d=5",
             "-f", "lavfi", "-i", "sine=f=660:d=5",
             "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest",
             os.path.join(d, "clipB_720p30.mp4")])
    # Pulsing tone (loud/quiet about twice a second) so timeline waveforms show shape.
    run(q + ["-f", "lavfi", "-i", "sine=f=220:d=12",
             "-af", "volume='0.15+0.85*abs(sin(2*PI*t*0.9))*abs(sin(2*PI*t*0.23))':eval=frame",
             "-c:a", "libmp3lame", os.path.join(d, "music.mp3")])
    # 400x400 RGBA: opaque orange 200x200 square centred on a transparent field.
    run(q + ["-f", "lavfi", "-i",
             "color=c=0xFF8000:s=200x200,format=rgba,pad=400:400:100:100:color=black@0",
             "-frames:v", "1", os.path.join(d, "logo.png")])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default=shutil.which("melt") or "melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--ffprobe", default="ffprobe")
    ap.add_argument("--workdir")
    a = ap.parse_args()

    d = a.workdir or tempfile.mkdtemp(prefix="pattistudio-engine-")
    os.makedirs(d, exist_ok=True)
    make_media(a.ffmpeg, d)
    sources = ["clipA.mp4", "clipB_720p30.mp4", "music.mp3", "logo.png"]
    before = {s: md5(os.path.join(d, s)) for s in sources}

    out = os.path.join(d, "out.mp4")
    # Clip A trimmed to frames 30..329 (300 frames), clip B first 300 frames
    # (mixed 720p30 source conformed to 1080p60), 30-frame luma dissolve.
    # Expected length: 300 + 300 - 30 = 570 frames.
    cmd = [a.melt, "-quiet", "-profile", "atsc_1080p_60",
           os.path.join(d, "clipA.mp4"), "in=30", "out=329",
           "-attach-cut", "affine",
           "transition.rect=0=0 0 1920 1080 1;299=-192 -108 2304 1296 1",
           os.path.join(d, "clipB_720p30.mp4"), "out=299",
           "-attach-cut", "boxblur", "hori=4", "vert=4",
           "-mix", "30", "-mixer", "luma", "-mixer", "mix:-1",
           "-track", os.path.join(d, "logo.png"), "out=569",
           "-track", "color:#00000000", "out=569",
           "-attach-cut", "dynamictext", "argument=Patti'studio engine test",
           "-track", os.path.join(d, "music.mp3"), "out=569",
           "-attach-cut", "volume", "level=-6",
           # Keyframed position/scale of the transparent PNG (Shotcut-style affine blend).
           "-transition", "affine", "a_track=0", "b_track=1",
           "rect=0=0 0 576 324 1;569=1344 756 576 324 1",
           "-transition", "affine", "a_track=0", "b_track=2",
           "-transition", "mix", "a_track=0", "b_track=3", "always_active=1",
           "-consumer", "avformat:" + out, "vcodec=libx264", "acodec=aac",
           "crf=23", "preset=veryfast", "real_time=-2", "terminate_on_pause=1"]
    run(cmd, stdout=subprocess.DEVNULL)

    info = probe(a.ffprobe, out)
    v = next(s for s in info["streams"] if s["codec_type"] == "video")
    au = [s for s in info["streams"] if s["codec_type"] == "audio"]
    failures = []

    def check(cond, msg):
        print(("PASS " if cond else "FAIL ") + msg)
        if not cond:
            failures.append(msg)

    check(v["codec_name"] == "h264", f"video codec h264 (got {v['codec_name']})")
    check((v["width"], v["height"]) == (1920, 1080), f"1920x1080 (got {v['width']}x{v['height']})")
    check(v["r_frame_rate"] == "60/1", f"60 fps (got {v['r_frame_rate']})")
    nb = int(v.get("nb_read_frames") or v.get("nb_frames") or 0)
    check(nb == 570, f"570 frames (got {nb})")
    check(len(au) == 1, "one audio stream")
    if au:
        vd, ad = float(v["duration"]), float(au[0]["duration"])
        check(abs(vd - ad) < 0.1, f"audio/video duration delta < 100 ms ({vd:.3f}s vs {ad:.3f}s)")
    # Transparent PNG check: at frame 0 the logo (fit into 576x324 at 0,0) is a
    # 324x324 box centred at (288,162); its opaque orange core must be visible.
    px = subprocess.run([a.ffmpeg, "-loglevel", "error", "-i", out, "-frames:v", "1",
                         "-vf", "format=rgb24,crop=2:2:288:162", "-f", "rawvideo", "-"],
                        check=True, capture_output=True).stdout
    r, g, b = px[0], px[1], px[2]
    check(r > 220 and 90 < g < 170 and b < 60, f"transparent PNG composited (pixel rgb={r},{g},{b})")
    after = {s: md5(os.path.join(d, s)) for s in sources}
    check(before == after, "source media unchanged")

    print(f"\n{len(failures)} failure(s); workdir: {d}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
