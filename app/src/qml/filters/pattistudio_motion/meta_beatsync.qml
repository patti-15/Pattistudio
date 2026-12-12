import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioBeatSync'
    name: qsTr('Zoom: Beat Sync (Music)')
    keywords: qsTr('zoom beat sync music bpm tempo rhythm pulse bounce trend', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_beatsync.qml'
}
