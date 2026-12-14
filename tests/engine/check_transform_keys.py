"""Check the Properties transform tracks with bundled melt and ffmpeg on PATH."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET


def command(*args):
    return run(args, capture_output=True, check=True, timeout=45).stdout


def check(root, fps):
    # The filter begins ten frames before the trimmed clip.
    project = ET.Element("mlt")
    ET.SubElement(project, "profile", width="320", height="180", progressive="1",
                  frame_rate_num=str(fps), frame_rate_den="1", sample_aspect_num="1",
                  sample_aspect_den="1", display_aspect_num="16", display_aspect_den="9")
    end = 20 + fps * 4
    source = ET.SubElement(project, "producer", id="source", out=str(end))
    for name, value in [("mlt_service", "color"), ("resource", "white")]:
        ET.SubElement(source, "property", name=name).text = value
    effect = ET.SubElement(source, "filter", {"in": "10", "out": str(end)})
    for name, value in [
        ("mlt_service", "affine"), ("shotcut:filter", "affineSizePosition"),
        ("background", "color:#00000000"), ("transition.threads", "0"),
        ("transition.b_alpha", "0"),
        ("transition.rect", f"10=0 0 320 180 1;{10 + 2*fps}=120 45 160 90 0.5"),
        ("transition.fix_rotate_x", f"{10 + 2*fps}=0;{10 + 3*fps}=90"),
    ]:
        ET.SubElement(effect, "property", name=name).text = value
    playlist = ET.SubElement(project, "playlist", id="clip")
    ET.SubElement(playlist, "entry", {"producer": "source", "in": "20", "out": str(end)})
    saved = root / "saved.mlt"
    command("melt", "-silent", "xml-string:" + ET.tostring(project, encoding="unicode"),
            "-consumer", f"xml:{saved}", "store=shotcut", "root=")
    assert ET.parse(saved).findtext(".//property[@name='shotcut:filter']") == "affineSizePosition"

    def sample(frame):
        target = root / f"frame-{fps}-{frame}.png"
        target.unlink(missing_ok=True)
        command("melt", "-silent", str(saved), f"in={frame}", f"out={frame}",
                "-consumer", f"avformat:{target}", "vcodec=png", "pix_fmt=rgba")
        rgba = command("ffmpeg", "-loglevel", "error", "-i", str(target),
                       "-pix_fmt", "rgba", "-f", "rawvideo", "-")
        assert len(rgba) == 320 * 180 * 4
        alpha = rgba[3::4]
        occupied = [i for i, a in enumerate(alpha[90*320:91*320]) if a > 10]
        return min(occupied), max(occupied), alpha[90*320+190]

    start, middle, last = sample(0), sample(fps), sample(2*fps)
    rotated = sample(3*fps)
    print(fps, start, middle, last, rotated)
    for actual, expected in [(start, (0, 319, 255)), (middle, (60, 299, 191)),
                             (last, (120, 279, 128))]:
        assert all(abs(a - b) <= 2 for a, b in zip(actual, expected)), (actual, expected)
    assert abs(rotated[1] - rotated[0] + 1 - 90) <= 2
    assert sample(4*fps - 1) == rotated
    assert sample(fps) == middle
    print(f"PASS {fps} fps, save, trim, position, scale, opacity, rotation, hold and reverse seek")


if __name__ == "__main__":
    with TemporaryDirectory() as directory:
        for rate in (30, 60):
            check(Path(directory), rate)
