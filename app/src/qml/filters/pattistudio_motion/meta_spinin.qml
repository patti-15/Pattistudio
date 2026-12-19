import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioSpinIn'
    name: qsTr('Zoom: Spin In')
    keywords: qsTr('spin rotate zoom in intro trend', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'affine'
    qml: 'ui_spinin.qml'
}
