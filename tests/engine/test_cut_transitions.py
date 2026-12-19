#!/usr/bin/env python3
"""Engine checks for the gaming cut transitions (Impact Cut, Chromatic Zoom,
Pixelate, Strobe Cut, Blur / Zoom In, Trailer Blackout, Invert Flash, Flash
Zoom, Pixel Glitch, Film Burn, Stretch, Light Sweep, Warm Leak, Dagger Slash,
Shadow Fog).

The timeline adds these as keyframed filters on the two clips at a cut
(`cutEffects()` in app/src/docks/timelinedock.cpp). This renders a test clip
through the same services and key shapes and checks that the frame on the cut
changes and that the clip is back to normal after the effect.

Usage:
    python3 tests/engine/test_cut_transitions.py [--melt melt] [--ffmpeg ffmpeg]
Exit code 0 = no failures.
"""
import argparse
import os
import subprocess
import sys
import tempfile

N = 8  # frames on side B, like 0.33 s at 24 fps

# Side B key shapes (the cut is frame 0, the effect is gone by frame N + 2).
# Each filter covers only its keys (in=0, out=last key), as the app adds them
# (limitToActiveRange() in timelinedock.cpp): the rest of the clip is not
# filtered at all, so it is untouched and plays at full speed.
CASES = {
    "Pixelate": [["-filter", "frei0r.pixeliz0r", "in=0", f"out={N}",
                  f"0=0h=0.09;{N}=0", f"1=0h=0.09;{N}=0"]],
    "Chromatic Zoom": [["-filter", "frei0r.rgbsplit0r", "in=0", f"out={N}",
                        "0=0.5", f"1=0h=0.62;{N}=0.5"]],
    "Strobe Cut": [["-filter", "brightness", "in=0", "out=5",
                    "level=0|=0.25;1|=2.6;2|=0.25;3|=2.6;4|=0.25;5|=1"]],
    # Blur, zoom and whip cuts: a Gaussian blur keyed on every frame (strong
    # IIR blur broke into streaks and was ~10x slower).
    "Blur Cut": [["-filter", "avfilter.gblur", "in=0", f"out={N}",
                  "av.sigma=" + ";".join(f"{f}={50 * (1 - f / N) ** 3:.2f}" for f in range(N + 1))]],
    "Impact Cut": [["-filter", "brightness", "in=0", f"out={N // 2}", f"level=0h=2.8;{N // 2}=1"],
                   ["-filter", "frei0r.rgbsplit0r", "in=0", f"out={N}", "0=0.5", f"1=0h=0.66;{N}=0.5"]],
    # Trailer Blackout, side B: a white flash and a punch-in that settles
    # (side A is the Dip to Black brightness key).
    "Trailer Blackout": [["-filter", "brightness", "in=0", f"out={N // 2}", f"level=0h=2.6;{N // 2}=1"],
                         ["-filter", "qtblend", "in=0", f"out={N}",
                          f"rect=0q=-15% -15% 130% 130% 1;{N}=0% 0% 100% 100% 1"]],
    # Invert Flash, side B: two black-and-white negative frames, a punch-in.
    "Invert Flash": [["-filter", "avfilter.eq", "in=0", "out=2", "av.contrast=0|=-1;2|=1",
                      "av.saturation=0|=0;2|=1"],
                     ["-filter", "qtblend", "in=0", f"out={N}",
                      f"rect=0q=-10% -10% 120% 120% 1;{N}=0% 0% 100% 100% 1"]],
    # Flash Zoom, side B: soften the close-up before the highlight rolloff.
    "Flash Zoom": [["-filter", "qtblend", "in=0", f"out={N}",
                    f"rect=0q=-17.5% -17.5% 135% 135% 1;{N}=0% 0% 100% 100% 1"],
                   ["-filter", "avfilter.gblur", "in=0", f"out={N}",
                    f"av.sigma=0h=5.5;{N}=0", f"av.sigmaV=0h=5.5;{N}=0"],
                   ["-filter", "brightness", "in=0", f"out={N}", f"level=0h=2.25;{N}=1"]],
    # Film Burn, side B: warm overexposed light with a bloom that clears.
    "Film Burn": [["-filter", "avfilter.colorbalance", "in=0", f"out={N}", f"av.rh=0=0.5;{N}=0",
                   f"av.bh=0=-0.45;{N}=0", f"av.rm=0=0.35;{N}=0", f"av.bm=0=-0.35;{N}=0"],
                  ["-filter", "avfilter.eq", "in=0", f"out={N}", f"av.brightness=0=0.42;{N}=0",
                   f"av.saturation=0=1.35;{N}=1"],
                  ["-filter", "avfilter.gblur", "in=0", f"out={N}", f"av.sigma=0=18;{N}=0",
                   f"av.sigmaV=0=18;{N}=0"]],
    # Stretch, side B: a sideways stretch and horizontal smear snap back.
    "Stretch": [["-filter", "qtblend", "in=0", f"out={N}",
                 f"rect=0=-65% -4% 230% 108% 1;{N}=0% 0% 100% 100% 1"],
                ["-filter", "avfilter.gblur", "in=0", f"out={N}", f"av.sigma=0=28;{N}=0",
                 f"av.sigmaV=0=0;{N}=0"]],
    # Light Sweep, side B: the slanted band of light (pattistudio_sweep in
    # libmltpattistudio) leaves the white-out and moves off the right edge.
    "Light Sweep": [["-filter", "pattistudio_sweep", "in=0", f"out={N}", f"x=0=0.5;{N}=1.2",
                     f"width=0q=0.9;{N}=0.08", f"light=0q=1;{N}=0.25", "saturation=0.4",
                     "angle=20", "softness=0.35"]],
    # Warm Leak, side B: a soft amber band (pattistudio_sweep with a tint)
    # drifts off the right edge, a rose band trailing it.
    "Warm Leak": [["-filter", "pattistudio_sweep", "in=0", f"out={N}", f"x=0=0.5;{N}=1.45",
                   f"width=0=1.0;{N}=0.3", f"light=0=0.56;{N}=0.06", "saturation=1",
                   f"tint=0=0.95;{N}=0.45", "tint_color=#ffffa040", "angle=-24", "softness=1"],
                  ["-filter", "pattistudio_sweep", "in=0", f"out={N}", f"x=0=0.3;{N}=1.25",
                   f"width=0=0.68;{N}=0.18", f"light=0=0.26;{N}=0.04", "saturation=1",
                   "tint=0.5", "tint_color=#ffff5a8c", "angle=-38", "softness=1"]],
    # Dagger Slash, side B: two crossing blade strokes (pattistudio_slash)
    # fade while the sliced pieces slide back together.
    "Dagger Slash": [["-filter", "pattistudio_slash", "in=0", f"out={N}", "draw1=1", "draw2=1",
                      f"split=0=0.035;{N // 2}=0.004;{N}=0", f"glow=0=1;{N}=0", "angle1=33",
                      "angle2=-33", "thickness=0.007", "color1=#ffa855f7", "color2=#ffd81838"]],
    # Shadow Fog, side B: violet smoke (pattistudio_fog) clears from the middle out.
    "Shadow Fog": [["-filter", "pattistudio_fog", "in=0", f"out={N}", f"amount=0h=1;{N}=0",
                    "density=0.96", "softness=0.6", "color=#ff481078"]],
    # Pixel Glitch, side B: blocks and an RGB split that fade after the cut.
    "Pixel Glitch": [["-filter", "frei0r.pixeliz0r", "in=0", f"out={N}",
                      f"0=0h=0.05;{N}=0", f"1=0h=0.05;{N}=0"],
                     ["-filter", "frei0r.rgbsplit0r", "in=0", f"out={N}", "0=0.5", f"1=0h=0.6;{N}=0.5"]],
}


W, H = 320, 180
FRAME = W * H * 3


def diff(a, b):
    # Mean absolute difference over every 7th byte of two rgb24 frames.
    step = 7
    return sum(abs(x - y) for x, y in zip(a[::step], b[::step])) / (len(a) // step)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    args = ap.parse_args()
    tmp = tempfile.mkdtemp(prefix="pattistudio-cuts-")
    src = os.path.join(tmp, "src.mp4")
    subprocess.run([args.ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc=size=320x180:rate=24:duration=2", "-c:v", "libx264", "-g", "1",
                    "-pix_fmt", "yuv420p", src], check=True)

    def render(name, filters):
        out = os.path.join(tmp, name.replace(" ", "_") + ".rgb")
        cmd = [args.melt, "-silent", "-profile", "atsc_720p_24", src, "in=0", "out=39"]
        for f in filters:
            cmd += f
        cmd += ["-consumer", "avformat:" + out, "f=rawvideo", "vcodec=rawvideo", "pix_fmt=rgb24",
                f"width={W}", f"height={H}", "an=1"]
        subprocess.run(cmd, check=True, capture_output=True, timeout=300)
        data = open(out, "rb").read()
        return [data[i:i + FRAME] for i in range(0, len(data) - FRAME + 1, FRAME)]

    # After the effect the filters are out of range: the frame is untouched.
    plain = render("plain", [])
    failures = 0
    for name, filters in CASES.items():
        got = render(name, filters)
        hit, after = diff(got[0], plain[0]), diff(got[N + 4], plain[N + 4])
        for label, ok, value in ((f"visible on the cut", hit > 4.0, hit),
                                 (f"untouched by frame {N + 4}", after < 0.5, after)):
            print(("PASS" if ok else "FAIL") + f" [{name}] {label} (mean diff {value:.2f})")
            failures += not ok
    print(f"\n{failures} failure(s); workdir: {tmp}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
