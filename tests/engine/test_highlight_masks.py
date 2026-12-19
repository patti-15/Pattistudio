"""Compare both optimized highlight masks with their original renders."""
import argparse
import copy
import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

import bench_effects as bench


def render(melt, directory, profile, source, filters, frames, width, height, reload=False):
    project = directory / "frame.mlt"
    output = directory / "frames.rgb"
    bench.write_xml(project, str(source), filters, frames)
    if reload:
        saved = directory / "saved.mlt"
        subprocess.run([melt, "-silent", "-profile", str(profile), str(project),
                        "-consumer", "xml:" + str(saved)], cwd=directory, check=True,
                       timeout=60, capture_output=True)
        root = ET.parse(saved)
        for key in ("filter.4", "filter.6"):
            prop = f"property[@name='{key}']"
            assert float(root.findtext(".//" + prop)) == float(filters[0].findtext(prop))
        project = saved
    output.unlink(missing_ok=True)
    subprocess.run([melt, "-silent", "-profile", str(profile), str(project),
                    "-consumer", "avformat:" + str(output), "f=rawvideo", "vcodec=rawvideo",
                    "pix_fmt=rgb24", "an=1", "real_time=-1", "terminate_on_pause=1"],
                   check=True, timeout=120, capture_output=True)
    assert output.stat().st_size == width * height * 3 * frames
    digest = hashlib.sha256()
    with output.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(block)
    return digest.digest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--melt", default="melt")
    args = ap.parse_args()
    frames = 12
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        for width, height in [(854, 480), (1920, 1080)]:
            profile = directory / "profile.txt"
            profile.write_text(bench.PROFILE.format(w=width, h=height), encoding="utf-8")
            source = directory / "source.mp4"
            bench.make_source(str(source), frames, height)

            def digest(filters, reload=False):
                return render(args.melt, directory, profile, source, filters, frames, width, height,
                              reload)

            baseline = digest([])
            for name, softness in [("Player", 0.2), ("Skill", 0.3)]:
                preset = Path(bench.SETS) / f"Patti'studio {name} Highlight"
                filters = bench.filters_of(preset)
                original = copy.deepcopy(filters)
                for key, value in [("filter.4", 0.22), ("filter.6", softness)]:
                    prop = f"property[@name='{key}']"
                    expected = struct.unpack("f", struct.pack("f", value))[0]
                    assert float(filters[0].findtext(prop)) == expected
                    original[0].find(prop).text = str(value)
                reference = digest(original)
                assert reference != baseline, f"{name} effect missing"
                assert digest(filters) == reference, f"{name} changed pixels at {height}p"
                assert digest(filters, True) == reference, f"{name} changed after saving"
                print(f"PASS {name} Highlight at {height}p, {frames} identical frames before/after save")


if __name__ == "__main__":
    main()
