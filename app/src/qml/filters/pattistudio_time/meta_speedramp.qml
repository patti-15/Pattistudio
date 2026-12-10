import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Link
    isAudio: false
    objectName: 'pattistudioSpeedRamp'
    name: qsTr('Speed Ramp')
    keywords: qsTr('speed ramp slow motion fast forward time hit velocity', 'search keywords for the Speed Ramp effect') + ' pattistudio'
    mlt_service: 'timeremap'
    qml: 'ui_speedramp.qml'
    allowMultiple: false
    seekReverse: true
}
