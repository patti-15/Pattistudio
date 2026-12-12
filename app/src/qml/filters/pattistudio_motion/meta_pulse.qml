import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioPulseZoom'
    name: qsTr('Zoom: Pulse (Beat)')
    keywords: qsTr('zoom pulse beat bounce motion trend', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_pulse.qml'
}
