import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioSlowZoom'
    name: qsTr('Zoom: Slow Push (Ken Burns)')
    keywords: qsTr('zoom slow ken burns push motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_slowzoom.qml'
}
