import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioPunchZoom'
    name: qsTr('Zoom: Punch In')
    keywords: qsTr('zoom punch in motion trend scale', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_punch.qml'
}
