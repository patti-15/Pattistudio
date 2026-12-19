"""Render exactly one timeline frame at a cut, then round-trip its full-size image."""

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path
from urllib.parse import quote

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
import shared
from exchange import folder, send_artwork
from pattimage.engine import Document, Layer, read_image
from PIL import Image


def verify(melt, root):
    def run(*args):
        subprocess.run([melt, "-silent", *args], cwd=root, check=True, timeout=60)

    shared.LOCAL = root
    folder().mkdir(parents=True)
    seq = root / "scene.mlt"
    run(
        "-profile",
        "atsc_1080p_60",
        "color:red",
        "out=4",
        "color:blue",
        "out=9",
        "-consumer",
        "xml:scene.mlt",
    )
    before = seq.read_bytes()
    for frame in (4, 5, 14):
        dest = folder() / f"Frame-{frame}.png"
        run(
            "-abort",
            "xml:" + quote(str(seq), safe=""),
            f"in={frame}",
            f"out={frame}",
            "-consumer",
            "avformat:" + str(dest),
            "an=1",
            "vcodec=png",
            "pix_fmt=rgba",
            "f=image2",
            "update=1",
            "real_time=-1",
        )
        pixels = read_image(dest)
        assert pixels.size == (1920, 1080)
        red, _, blue, alpha = pixels.getpixel((960, 540))
        assert alpha == 255
        assert (red > 240 and blue < 10) if frame < 5 else (red < 10 and blue > 240)
        doc = Document(pixels.size, [Layer(dest.stem, pixels)])
        result = send_artwork(doc, "Test project")
        with Image.open(result) as artwork:
            assert (
                artwork.size == pixels.size
                and artwork.tobytes() == doc.render().tobytes()
            )
        print(f"PASS frame {frame} at 1920x1080 and lossless artwork export")
    assert seq.read_bytes() == before


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--melt", default="melt")
    args = parser.parse_args()
    binary = Path(args.melt)
    with tempfile.TemporaryDirectory() as temp:
        verify(str(binary.resolve()) if binary.is_file() else args.melt, Path(temp))
