import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioFlashOut'
    name: qsTr('Flash: White Out')
    keywords: qsTr('flash white light out transition', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'brightness'
    qml: 'ui_flashout.qml'
}
