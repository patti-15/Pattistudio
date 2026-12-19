import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioZoomFocus'
    name: qsTr('Zoom Focus')
    keywords: qsTr('zoom focus box region punch in highlight player skill', 'search keywords for the Zoom Focus video filter') + ' pattistudio zoom focus'
    mlt_service: 'affine'
    qml: 'ui.qml'
    vui: 'vui.qml'
    allowMultiple: true
}
