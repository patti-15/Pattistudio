"""Check normalized region mask geometry and selected frame range in bundled melt."""
import sys
import tempfile
import subprocess
from pathlib import Path


def check(root, shape, operation):
    args = [shape, .4, .5, .2, .25, .5, 0, 0, 1, operation]
    props = ''.join(f'<property name="{i}">{v}</property>' for i,v in enumerate(args))
    path = root / "region.mlt"
    path.write_text(f"""<mlt LC_NUMERIC="C"><producer id="p" in="0" out="9">
      <property name="mlt_service">color</property><property name="resource">#ffffffff</property>
      <filter in="3" out="5"><property name="mlt_service">frei0r.alphaspot</property>{props}</filter>
      </producer><playlist><entry producer="p" in="2" out="6"/></playlist></mlt>""")
    output = root / "out.rgba"
    subprocess.run([sys.argv[1], "-silent", "-profile", "atsc_1080p_30", str(path), "-consumer",
                    "avformat:" + str(output), "f=rawvideo", "vcodec=rawvideo", "pix_fmt=rgba",
                    "width=320", "height=180", "an=1", "real_time=-1"], check=True, timeout=30)
    raw = output.read_bytes()
    assert len(raw) == 5 * 320 * 180 * 4
    for frame in range(5):
        for x, y, inside in [(128, 90, True), (70, 90, True), (70, 52, shape == 0),
                             (40, 90, False), (128, 30, False), (200, 90, False)]:
            alpha = raw[4 * (frame * 320 * 180 + y * 320 + x) + 3]
            visible = frame in (0, 4) or inside == (operation == .5)
            assert alpha == 255 * visible, (shape, operation, frame, x, y, alpha)

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        for shape in [0, 1/3]:
            for op in [.5, 1]:
                check(Path(folder), shape, op)
    print("PASS: rectangle and ellipse copy/erase on a trimmed producer, including both edges")
