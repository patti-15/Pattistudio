"""EDIT-001. Render synthetic split clips, a nested project and a dB envelope."""
import array
import math
from pathlib import Path
import subprocess
import tempfile


def main(folder):
    def run(*args):
        subprocess.run(args, check=True, cwd=folder, stdout=subprocess.DEVNULL)

    d = Path(".")
    src = d / "clip.mp4"
    run("ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc2=s=320x180:r=30:d=6",
        "-pix_fmt", "yuv420p", src)
    melt = ["melt", "-silent", "-profile", "atsc_720p_30"]
    seq = d / "sequence.mlt"
    run(*melt, f"timewarp:3:{src}", "in=0", "out=29", f"timewarp:5:{src}", "in=18", "out=35",
        "-consumer", f"xml:{seq}")
    raw = d / "frames.rgb"
    run(*melt, f"xml-clip:{seq}", "-consumer", f"avformat:{raw}", "vcodec=rawvideo",
        "pix_fmt=rgb24", "f=rawvideo", "s=160x90", "an=1")
    pixels = (folder / raw).read_bytes()
    size = 160 * 90 * 3
    assert len(pixels) == 48 * size, len(pixels) / size
    assert all(max(pixels[i:i+size]) > 100 for i in range(0, len(pixels), size))
    print("PASS nested 3x/5x cuts: 48 non-black frames")
    tone = d / "tone.wav"
    run("ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i", "sine=frequency=440:duration=2",
        "-ar", "48000", tone)
    raw = d / "tone.raw"
    run(*melt, tone, "out=59", "-attach", "volume", "level=0=0;29=-20;59=0", "-consumer",
        f"avformat:{raw}", "vn=1", "acodec=pcm_s16le", "f=s16le", "ac=1", "ar=48000")
    samples = array.array("h", (folder / raw).read_bytes())

    def rms(i):
        section = samples[i*1600:(i+2)*1600]
        return math.sqrt(sum(x*x for x in section) / len(section))

    assert rms(1) > rms(28) * 4 and rms(56) > rms(28) * 4
    print("PASS volume keys: 0 / -20 / 0 dB")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        main(Path(folder))
