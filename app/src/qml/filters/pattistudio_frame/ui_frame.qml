import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    width: 300
    height: 80

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8

        Label {
            text: filter.get('pattistudio:frameName') || qsTr('Animated frame')
            font.bold: true
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr('Plays round this clip and loops. To change it, remove this effect and add another frame from the Logo chip of the Effects panel.')
        }
    }
}
