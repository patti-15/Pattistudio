import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioShake'
    name: qsTr('Camera Shake')
    keywords: qsTr('shake camera handheld motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_shake.qml'
}
