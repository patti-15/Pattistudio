"""Render both sides of check_effect_browser.cpp's paths using the bundled melt."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from test_cut_transitions import N, W, H, FRAME, diff


def filters(samples, outgoing):
    values = {"rect": [], "av.sigma": [], "av.sigmaV": [], "level": [], "1": []}
    start = 4 if outgoing else 0
    for index, (zoom, x, y, horizontal, vertical, light, split) in enumerate(
            samples if outgoing else reversed(samples)):
        key = f"{index}="  # limitToActiveRange rebases keys relative to filter in
        w = 100 * zoom
        values["rect"].append(key + f"{50-w/2+x:.2f}% {50-w/2+y:.2f}% {w:.2f}% {w:.2f}% 1")
        for param, v in (("av.sigma", horizontal), ("av.sigmaV", vertical), ("level", light)):
            values[param].append(key + f"{v:.3f}")
        values["1"].append(key + f"{.5+split:.5f}")

    def service(name, *params):
        return ["-filter", name, f"in={start}", f"out={start+N}",
                *(k + "=" + ";".join(values[k]) for k in params)]

    result = service("qtblend", "rect") + service("avfilter.gblur", "av.sigma", "av.sigmaV")
    if any(row[-1] for row in samples):
        result += service("frei0r.rgbsplit0r", "1") + ["0=0.5"]
    return result + service("brightness", "level")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("paths", type=Path)
    parser.add_argument("--melt", default="melt")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    cases = {}
    for line in args.paths.read_text().splitlines():
        name, outgoing, i, *sample = line.split()
        samples = cases.setdefault((name, bool(int(outgoing))), [])
        assert int(i) == len(samples)
        samples.append(list(map(float, sample)))
    assert len(cases) == 12
    with tempfile.TemporaryDirectory() as tmp:
        src = str(Path(tmp) / "source.mp4")
        subprocess.run([args.ffmpeg, "-loglevel", "error", "-f", "lavfi", "-i",
                        "testsrc2=size=320x180:rate=24:duration=1", "-c:v", "libx264",
                        "-g", "1", "-pix_fmt", "yuv420p", src], check=True, timeout=30)

        def render(name, args_filter):
            output = Path(tmp) / (name + ".rgb")
            subprocess.run([args.melt, "-silent", "-profile", "atsc_720p_24", src, "in=0", "out=12",
                            *args_filter, "-consumer", "avformat:" + str(output), "f=rawvideo",
                            "vcodec=rawvideo", "pix_fmt=rgb24", f"width={W}", f"height={H}", "an=1"],
                           check=True, timeout=90, capture_output=True)
            raw = output.read_bytes()
            assert len(raw) >= 13 * FRAME
            return [raw[i:i+FRAME] for i in range(0, len(raw), FRAME)]

        plain = render("plain", [])
        for (style, outgoing), samples in cases.items():
            assert len(samples) == N + 1
            name = style + ("-out" if outgoing else "-in")
            frames = render(name, filters(samples, outgoing))
            cut, rest = (12, 0) if outgoing else (0, 12)
            hit = diff(frames[cut], plain[cut])
            clean = diff(frames[rest], plain[rest])
            print(f"{name}: cut {hit:.2f}, outside {clean:.2f}", flush=True)
            assert hit > 4 and clean < .5
            if style == "eclipse":
                assert sum(frames[cut]) < .25 * sum(plain[cut])


if __name__ == "__main__":
    main()
