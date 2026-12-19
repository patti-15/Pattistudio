"""Run the compiled check_scoreboard program and test its real MLT output.

python tests/engine/check_scoreboard_mlt.py path/to/board-check.exe
The executable needs Qt Core/Gui. The MLT and ffmpeg tools must be on PATH.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET


def run(cmd, cwd):
    result = subprocess.run(cmd, cwd=cwd, capture_output=True, timeout=90)
    if result.returncode:
        raise RuntimeError((cmd[:2], result.returncode, result.stderr[-600:]))
    return result.stdout


def test_project(path):
    root = path.parent.parent
    profile = ET.parse(path).find("profile")
    fps = round(int(profile.get("frame_rate_num")) / int(profile.get("frame_rate_den")))
    project = ET.Element("mlt")
    project.append(profile)
    producer = ET.SubElement(project, "producer", id="score", **{"in": "0", "out": str(180 * fps - 1)})
    metadata = '{"kind":"scoreboard","scores":[[60000000,1,0]]}'
    for key, value in [("resource", path.relative_to(root).as_posix()), ("mlt_service", "xml"),
                       ("shotcut:virtual", "1"), ("pattistudio:statcard", metadata)]:
        ET.SubElement(producer, "property", name=key).text = value
    # Simulate the editor's producer XML round trip before placing a cut.
    run(["melt", "-silent", "xml-string:" + ET.tostring(project, encoding="unicode"),
         "-consumer", "xml:roundtrip.mlt", "store=shotcut", "root="], root)
    saved = ET.parse(root / "roundtrip.mlt").find("producer")
    assert saved.findtext("property[@name='pattistudio:statcard']") == metadata
    assert saved.findtext("property[@name='mlt_service']") == "xml"
    project.remove(producer)
    project.append(saved)
    playlist = ET.SubElement(project, "playlist")
    # Cut 10 seconds from the head. Source 60.0 must now be clip time 50.0.
    ET.SubElement(playlist, "entry", producer=saved.get("id"),
                  **{"in": str(10 * fps), "out": str(180 * fps - 1)})
    ET.ElementTree(project).write(root / "cut.mlt")

    def sample(frame):
        target = root / "frame.png"
        target.unlink(missing_ok=True)
        run(["melt", "-silent", "cut.mlt", f"in={frame}", f"out={frame}",
             "-consumer", "avformat:frame.png", "vcodec=png", "pix_fmt=rgba"], root)
        pixels = run(["ffmpeg", "-loglevel", "error", "-i", "frame.png", "-pix_fmt", "rgba",
                      "-f", "rawvideo", "-"], root)
        assert len(pixels) == 960 * 540 * 4 and pixels[3] == 0
        assert pixels[(500 * 960 + 820) * 4 + 3] > 160
        return pixels

    start = sample(0)
    point = sample(50 * fps)
    settled = sample(52 * fps)
    assert start != point and start != settled and settled != point
    assert sample(50 * fps - 1) == start
    assert sample(80 * fps - 1) == settled
    assert sample(80 * fps) != settled
    assert sample(81 * fps) == sample(160 * fps)
    assert sample(50 * fps) == point
    print(f"PASS {fps} fps: transparency, save, trim, exact score cut, seek and late hold")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("program", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        run([str(args.program.resolve()), directory], root)
        paths = list(root.glob("*/*.mlt"))
        assert len(paths) == 2
        for path in paths:
            test_project(path)
