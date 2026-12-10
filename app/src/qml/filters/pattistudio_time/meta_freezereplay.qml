import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Link
    isAudio: false
    objectName: 'pattistudioFreezeReplay'
    name: qsTr('Freeze & Replay')
    keywords: qsTr('freeze frame replay rewind instant replay slow motion highlight', 'search keywords for the Freeze and Replay effect') + ' pattistudio'
    mlt_service: 'timeremap'
    qml: 'ui_freezereplay.qml'
    allowMultiple: false
    seekReverse: true
}
