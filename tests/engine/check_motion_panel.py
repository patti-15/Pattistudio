"""Optional Qt checks for the actual motion panel functions (PySide6-Essentials)."""
import os
from pathlib import Path
import re
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QJSEngine

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/elements"))
from make_looks import motion_blur_keys


def main():
    app = QGuiApplication([])
    engine = QJSEngine()
    text = (ROOT / "app/src/qml/filters/pattistudio_motion/PresetUi.qml").read_text()
    functions = text[text.index("function fps()"):text.index("    width: 350")]
    result = engine.evaluate(functions + """
        var profile = {fps: 60}, strengthSlider = {value: 50}, secondsSpinner = {value: 0.5};
        var kind, service, data;
        var filter = {duration: 0, get: function() {return service;},
                      set: function(k, v) {data[k] = v;}};
        function run(effect, length, mlt) {
            kind = effect;
            service = mlt;
            filter.duration = length;
            data = {};
            build();
            return data;
        }
    """)
    assert not result.isError(), result.toString()

    def run(kind, length, service="qtblend"):
        value = engine.evaluate(f"run('{kind}', {length}, '{service}')")
        assert not value.isError(), value.toString()
        return value.toVariant()

    for size in (2, 3, 6, 12, 30, 31, 32, 46, 80, 180):
        for kind in ("blurin", "blurout"):
            outgoing = kind == "blurout"
            count = min(size - 1, 30)
            start = size - count - 1 if outgoing else 0
            props = run(kind, size, "avfilter.gblur")
            expected = motion_blur_keys(0.45, start, count, outgoing)
            for name, value in expected.items():
                actual = props[name].split(";")
                reference = value.split(";")
                assert len(actual) == len(reference)
                for a, b in zip(actual, reference):
                    assert a.split("=")[0] == b.split("=")[0]
                    assert abs(float(a.split("=")[1]) - float(b.split("=")[1])) < 0.011
        for kind in ("pulse", "impact", "beatloop", "shake", "flashout", "zoomout"):
            for value in run(kind, size).values():
                if isinstance(value, str) and "=" in value:
                    frames = [int(re.match(r"\d+", k).group()) for k in value.split(";")]
                    assert frames == sorted(set(frames)) and frames[-1] < size, (kind, value)
        assert run("impact", size)["rect"].endswith("100.00% 100.00% 1")
    assert ";60=" in run("beatloop", 80)["rect"]
    assert run("blurin", 80, "frei0r.IIRblur")["0"] == "0e=0.450;30=0"
    assert run("blurout", 80, "frei0r.IIRblur")["0"] == "49d=0;79=0.450"
    print("PASS motion panel keys, 10 clip lengths, beat timing and legacy blur")


if __name__ == "__main__":
    main()
