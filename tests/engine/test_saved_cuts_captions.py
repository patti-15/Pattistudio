# SPDX-License-Identifier: GPL-3.0-or-later
"""Run with --melt path/to/melt.exe. Uses generated media only."""
import argparse
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image
from test_head_to_head import PROFILE, TIMER, render


def check_cuts(melt, tmp):
    xml = """<mlt><producer id="a" in="0" out="299">
        <property name="mlt_service">color</property>
        <property name="resource">red</property>
        <property name="length">300</property>
        <property name="shotcut:bins">Saved Cuts</property>
        <filter><property name="mlt_service">brightness</property>
        <property name="level">0.75</property></filter></producer>
        <playlist id="p"><entry producer="a" in="12" out="48"/>
        <entry producer="a" in="111" out="169"/></playlist></mlt>"""
    out = Path(tmp) / "cuts.mlt"
    subprocess.run([melt, "-silent", "xml-string:" + xml, "-consumer", "xml:" + str(out),
                    "all=1", "store=shotcut", "time_format=frames"], cwd=tmp,
                   check=True, timeout=30)
    tree = ET.parse(out)
    entries = [(e.get("in"), e.get("out")) for e in tree.iter("entry") if e.get("producer") == "a"]
    assert entries == [("12", "48"), ("111", "169")], entries
    assert tree.findtext('.//property[@name="shotcut:bins"]') == "Saved Cuts"
    assert tree.findtext('.//filter/property[@name="level"]') == "0.75"


def check_pop(melt, tmp):
    args = {"argument": "WHY", "family": "Impact", "size": "88", "weight": "800",
            "fgcolour": "#ffffda39", "bgcolour": "#00000000", "olcolour": "#ff080810",
            "outline": "8", "halign": "center", "valign": "middle", "geometry": "144 702 1632 280 1"}
    props = "".join(f'<property name="{k}">{v}</property>' for k, v in args.items())
    motion = """</filter><filter in="0" out="119"><property name="mlt_service">qtblend</property>
        <property name="rect">0~=288 252.72 1344 756 .65;2~=-96 -84.24 2112 1188 1;5=0 0 1920 1080 1</property>"""
    xml = TIMER % (PROFILE, "dynamictext", props, motion)
    widths = []
    for frame in (0, 2, 5, 8):
        with Image.open(render(melt, tmp, str(frame), xml, frame)) as image:
            box = image.getchannel("R").point(lambda x: 255 if x > 90 else 0).getbbox()
            assert box and abs(box[0] + box[2] - 1920) < 30 and box[1] > 650, box
            widths.append(box[2] - box[0])
    assert widths[0] < widths[2] < widths[1] and widths[2] == widths[3], widths


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--melt", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        check_cuts(args.melt, tmp)
        check_pop(args.melt, tmp)
    print("Saved Cuts XML and caption pop passed")
