import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut

// Premiere-style Crop on top of qtcrop: the four edges in percent of the
// frame are stored as one rectangle; outside it is transparent.
Item {
    property bool loading: true

    function edgesFromFilter() {
        const r = filter.getRect('rect');
        const w = profile.width;
        const h = profile.height;
        loading = true;
        leftSlider.value = r.width > 0 ? Math.round(1000 * r.x / w) / 10 : 0;
        topSlider.value = r.height > 0 ? Math.round(1000 * r.y / h) / 10 : 0;
        rightSlider.value = r.width > 0 ? Math.round(1000 * (w - r.x - r.width) / w) / 10 : 0;
        bottomSlider.value = r.height > 0 ? Math.round(1000 * (h - r.y - r.height) / h) / 10 : 0;
        loading = false;
    }

    function writeRect() {
        if (loading)
            return;
        const w = profile.width;
        const h = profile.height;
        let left = leftSlider.value / 100 * w;
        let top = topSlider.value / 100 * h;
        let right = rightSlider.value / 100 * w;
        let bottom = bottomSlider.value / 100 * h;
        const rw = Math.max(1, w - left - right);
        const rh = Math.max(1, h - top - bottom);
        filter.set('rect', Qt.rect(left, top, rw, rh));
    }

    width: 350
    height: 180
    Component.onCompleted: {
        if (filter.isNew) {
            filter.set('rect', Qt.rect(0, 0, profile.width, profile.height));
            filter.set('radius', 0);
            filter.set('color', '#00000000');
        }
        edgesFromFilter();
    }

    GridLayout {
        columns: 3
        anchors.fill: parent
        anchors.margins: 8

        Label {
            text: qsTr('Left')
            Layout.alignment: Qt.AlignRight
        }
        Shotcut.SliderSpinner {
            id: leftSlider
            minimumValue: 0
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: writeRect()
        }
        Shotcut.UndoButton {
            onClicked: leftSlider.value = 0
        }

        Label {
            text: qsTr('Top')
            Layout.alignment: Qt.AlignRight
        }
        Shotcut.SliderSpinner {
            id: topSlider
            minimumValue: 0
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: writeRect()
        }
        Shotcut.UndoButton {
            onClicked: topSlider.value = 0
        }

        Label {
            text: qsTr('Right')
            Layout.alignment: Qt.AlignRight
        }
        Shotcut.SliderSpinner {
            id: rightSlider
            minimumValue: 0
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: writeRect()
        }
        Shotcut.UndoButton {
            onClicked: rightSlider.value = 0
        }

        Label {
            text: qsTr('Bottom')
            Layout.alignment: Qt.AlignRight
        }
        Shotcut.SliderSpinner {
            id: bottomSlider
            minimumValue: 0
            maximumValue: 100
            decimals: 1
            suffix: ' %'
            onValueChanged: writeRect()
        }
        Shotcut.UndoButton {
            onClicked: bottomSlider.value = 0
        }

        Item {
            Layout.columnSpan: 3
            Layout.fillHeight: true
        }
    }
}
