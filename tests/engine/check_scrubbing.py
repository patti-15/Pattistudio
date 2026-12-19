"""Exercise the actual timeline MouseArea offscreen with PySide6-Essentials."""
import os
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QPoint, Qt, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest


def main():
    app = QGuiApplication([])
    view = QQuickView()
    path = Path(__file__).resolve().parents[2] / "app/src/qml/views/timeline/timeline.qml"
    source = path.read_text(encoding="utf-8")
    start = source.rindex("MouseArea {", 0, source.index("id: scrubMouseArea"))
    area = source[start:source.index("id: scrubTimer")].rsplit("Timer {", 1)[0]
    qml = """import QtQuick
    Item {
        id: root
        width: 500; height: 100
        property int frame: -1
        property int calls: 0
        QtObject {
            id: timeline
            property int position: -1
            onPositionChanged: { root.calls++; root.frame = position; }
        }
        QtObject { id: tracksFlickable; property real contentX: 10; property real contentY: 0; property real y: 0 }
        QtObject { id: multitrack; property real scaleFactor: 2 }
        Item { id: rulerFlickable; height: 50 }
        Item { id: selectionBox; visible: false }
        Item { id: cursorBox }
        QtObject { id: bubbleHelp; function hide() {} }
        QtObject { id: settings; property bool timelineRectangleSelect: true }
    """ + area + "}"
    component = QQmlComponent(view.engine())
    url = QUrl("file:///Scrub.qml")
    component.setData(qml.encode(), url)
    assert component.isReady(), component.errors()
    root = component.create()
    view.setContent(url, component, root)
    view.show()
    QTest.qWait(50)
    QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, QPoint(10, 10))
    assert root.property("frame") == 10
    for x in range(12, 201, 2):
        QTest.mouseMove(view, QPoint(x, 10), 0)
    QTest.qWait(70)
    assert root.property("frame") == 105 and root.property("calls") < 10
    QTest.mouseMove(view, QPoint(290, 10), 0)
    QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, QPoint(290, 10), 0)
    assert root.property("frame") == 150
    QTest.qWait(60)
    assert root.property("frame") == 150
    print("PASS click, burst and release at frame 150,", root.property("calls"), "position changes")


if __name__ == "__main__":
    main()
