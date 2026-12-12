import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioBeatLoop'
    name: qsTr('Zoom: Beat Loop')
    keywords: qsTr('zoom beat loop pulse heartbeat music trend', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_beatloop.qml'
}
