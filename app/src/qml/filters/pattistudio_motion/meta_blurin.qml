import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioBlurIn'
    name: qsTr('Blur: In')
    keywords: qsTr('blur in focus transition motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'frei0r.IIRblur'
    qml: 'ui_blurin.qml'
}
