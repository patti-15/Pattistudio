import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Link
    isAudio: false
    objectName: 'pattistudioHitStop'
    name: qsTr('Hit Stop')
    keywords: qsTr('hit stop freeze frame impact pause fighting game gaming hit', 'search keywords for the Hit Stop effect') + ' pattistudio'
    mlt_service: 'timeremap'
    qml: 'ui_hitstop.qml'
    allowMultiple: false
    seekReverse: false
}
