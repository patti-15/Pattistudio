"""Exercise individual track heights with Qt Quick and the MLT XML consumer."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine


def check_ui():
    engine = QQmlEngine()
    path = Path(__file__).resolve().parents[2] / "app/src/qml/views/timeline/timeline.qml"
    text = path.read_text(encoding="utf-8")
    functions = text[text.index("function scaledTrackHeight"):text.index("property bool inlineAudioControlsEnabled")]
    qml = """import QtQuick
    Item {
        id: root
        property int base: 76
        ListModel {
            id: multitrack
            function setTrackHeightFactor(row, factor) {
                setProperty(row, "trackHeightFactor", factor);
            }
        }
        Repeater {
            id: tracksRepeater
            model: multitrack
            delegate: Item { height: root.scaledTrackHeight(model.trackHeightFactor) }
        }
        function heights() {
            let result = [];
            for (let i = 0; i < tracksRepeater.count; ++i)
                result.push(tracksRepeater.itemAt(i).height);
            return result.join(",");
        }
        function exercise() {
            multitrack.append({trackHeightFactor: 1.0});
            multitrack.append({trackHeightFactor: 1.0});
            adjustTrackHeight(1, 20);
            let states = [heights()];
            multitrack.insert(0, {trackHeightFactor: 1.0});
            states.push(heights());
            multitrack.move(2, 0, 1);
            states.push(heights());
            multitrack.remove(1);
            states.push(heights());
            base = 152;
            states.push(heights());
            adjustTrackHeight(0, 1000);
            adjustTrackHeight(1, -1000);
            states.push(heights());
            return states.join("/");
        }
    """ + functions.replace("Logic.trackHeight()", "root.base") + "}"
    component = QQmlComponent(engine)
    component.setData(qml.encode(), QUrl("file:///Height.qml"))
    assert component.isReady(), component.errors()
    root = component.create()
    actual = root.exercise()
    assert actual == "76,96/76,76,96/96,76,76/96,76/192,152/800,40", actual
    print("PASS Qt resizing, insert, move, delete, common scaling and limits")


def check_xml(melt):
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        source = work / "source.mlt"
        source.write_text("""<mlt>
          <playlist id="normal"><property name="shotcut:pattistudioTrackKind">graphics</property>
            <blank length="10"/></playlist>
          <playlist id="tall"><property name="shotcut:pattistudioHeightScale">12632</property>
            <property name="shotcut:pattistudioTrackKind">effects</property>
            <blank length="10"/></playlist>
          <tractor><property name="shotcut:pattistudioPixelArt">1</property>
            <track producer="normal"/><track producer="tall"/></tractor>
        </mlt>""", encoding="utf-8")
        for i in range(2):
            target = work / f"saved{i}.mlt"
            subprocess.run([melt, "-silent", str(source), "-consumer", "xml:" + str(target),
                            "store=shotcut"],
                           cwd=work, env={**os.environ, "MLT_XML_DEEP": "1"},
                           capture_output=True, check=True, timeout=30)
            xml = ET.parse(target)
            values = [p.findtext("property[@name='shotcut:pattistudioHeightScale']")
                      for p in xml.findall("playlist") if p.find("blank") is not None]
            assert values == [None, "12632"], values
            kinds = [p.text for p in xml.findall("playlist/property[@name='shotcut:pattistudioTrackKind']")]
            assert kinds == ["graphics", "effects"], kinds
            assert xml.findtext("tractor/property[@name='shotcut:pattistudioPixelArt']") == "1"
            source = target
    print("PASS MLT track heights, kinds and Pixel Art survived two XML saves")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--melt", default="melt")
    app = QGuiApplication([])
    check_ui()
    check_xml(parser.parse_args().melt)
