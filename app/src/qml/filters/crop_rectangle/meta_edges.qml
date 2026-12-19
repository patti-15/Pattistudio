import QtQuick
import org.shotcut.qml

// Patti'studio (owner report 2026-12-09): Premiere-style Crop. Left, Top,
// Right and Bottom in percent; the picture stays where it is and the cropped
// edges become transparent, so the tracks below show through.
Metadata {
    type: Metadata.Filter
    objectName: 'cropEdges'
    name: qsTr('Crop')
    keywords: qsTr('trim remove edges cut', 'search keywords for the Crop video filter') + ' crop premiere #rgba'
    mlt_service: 'qtcrop'
    qml: 'ui_edges.qml'
    icon: 'icon.webp'
}
