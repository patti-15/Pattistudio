import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioSwing'
    name: qsTr('Swing (Tilt)')
    keywords: qsTr('swing tilt rotate sway wobble motion trend', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'affine'
    qml: 'ui_swing.qml'
}
