import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioFlashIn'
    name: qsTr('Flash: White In')
    keywords: qsTr('flash white light in transition', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'brightness'
    qml: 'ui_flashin.qml'
}
