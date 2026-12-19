#!/usr/bin/env python3
"""Build the Patti'studio minimal icon theme from Lucide SVGs (ISC license).

1. Downloads the SVGs named in icon_map.txt into assets/icons/lucide/ (kept in git).
2. Renders thin-stroke monochrome PNGs into app/icons/pattistudio/{32x32,64x64}/
   using rsvg-convert, and writes index.theme (Inherits=dark, so any icon not
   mapped falls back to the upstream dark theme).
3. Prints the <file> lines for app/icons/resources.qrc.

Usage: python3 scripts/icons/build_icons.py [--offline]
"""
import os
import re
import subprocess
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "assets", "icons", "lucide")
OUT = os.path.join(ROOT, "app", "icons", "pattistudio")
STROKE = "#d9d9de"
WIDTH = "1.6"
URL = "https://raw.githubusercontent.com/lucide-icons/lucide/main/icons/{}.svg"


def main():
    offline = "--offline" in sys.argv
    os.makedirs(SRC, exist_ok=True)
    pairs = []
    for line in open(os.path.join(os.path.dirname(__file__), "icon_map.txt")):
        line = line.split("#")[0].split()
        if len(line) == 2:
            pairs.append(tuple(line))
    for _, lucide in sorted({p[1]: p for p in pairs}.values(), key=lambda p: p[1]):
        path = os.path.join(SRC, lucide + ".svg")
        if not os.path.exists(path) and not offline:
            urllib.request.urlretrieve(URL.format(lucide), path)
    files = []
    for size in (32, 64):
        d = os.path.join(OUT, f"{size}x{size}")
        os.makedirs(d, exist_ok=True)
        for name, lucide in pairs:
            svg = open(os.path.join(SRC, lucide + ".svg")).read()
            svg = svg.replace('stroke="currentColor"', f'stroke="{STROKE}"')
            svg = re.sub(r'stroke-width="[^"]*"', f'stroke-width="{WIDTH}"', svg, count=1)
            png = os.path.join(d, name + ".png")
            subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), "-o", png],
                           input=svg.encode(), check=True)
            files.append(f"pattistudio/{size}x{size}/{name}.png")
    with open(os.path.join(OUT, "index.theme"), "w") as f:
        f.write("[Icon Theme]\nName=pattistudio\nComment=Patti'studio minimal icons "
                "(Lucide, ISC license)\nInherits=dark\nDirectories=32x32,64x64\n\n"
                "[32x32]\nSize=32\nType=Fixed\n\n[64x64]\nSize=64\nType=Fixed\n")
    files.append("pattistudio/index.theme")
    for f in files:
        print(f"        <file>{f}</file>")


if __name__ == "__main__":
    main()
