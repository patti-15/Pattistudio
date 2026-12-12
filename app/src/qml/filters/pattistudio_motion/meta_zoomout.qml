import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioZoomOut'
    name: qsTr('Zoom: Out Reveal')
    keywords: qsTr('zoom out reveal motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_zoomout.qml'
}
