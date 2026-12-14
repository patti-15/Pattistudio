"""Warm redraw and mask microbenchmarks on generated inputs, not a UI latency claim."""

import statistics
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "apps"))
from pattimage.engine import STYLES, Document, Layer, modify
from PIL import Image, ImageDraw
from PySide6.QtWidgets import QApplication


def median_ms(fn, count=5):
    values = []
    for _ in range(count):
        start = time.perf_counter()
        fn()
        values.append((time.perf_counter() - start) * 1000)
    return round(statistics.median(values), 2)


def benchmark(size, count):
    w, h = size
    sprite = Image.new("RGBA", (200, 150))
    ImageDraw.Draw(sprite).ellipse((1, 5, 194, 146), fill="#539ce8")
    styles = {k: STYLES[k] for k in ("Stroke", "Drop Shadow", "Outer Glow")}
    doc = Document(size, [Layer("Background", Image.new("RGBA", size, "#20202a"))])
    for n in range(count - 3):
        doc.add(Layer(str(n), sprite, x=(n * 238) % w, y=(n * 163) % h))
    for n in range(2):
        doc.add(Layer("Title", text="Title", effects=styles, x=300 * n, y=200 * n))
    mask = doc.layer.on_canvas(size).getchannel("A")
    cold = median_ms(doc.render, 1)
    warm = median_ms(doc.render)
    masks = median_ms(lambda: modify(modify(mask, "Expand", 5), "Contract", 5))
    doc.checkpoint()
    doc.update(x=30)
    undo = median_ms(lambda: (doc.history(), doc.history(True)), 25)
    print(
        f"{w}x{h} {count} layers: cold {cold}, warm {warm}, masks {masks}, history {undo} ms"
    )


if __name__ == "__main__":
    app = QApplication([])
    for settings in [((1280, 720), 10), ((1920, 1080), 20), ((3840, 2160), 30)]:
        benchmark(*settings)
