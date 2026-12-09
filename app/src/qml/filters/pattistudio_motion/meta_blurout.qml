import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioBlurOut'
    name: qsTr('Blur: Out')
    keywords: qsTr('blur out focus transition motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'frei0r.IIRblur'
    qml: 'ui_blurout.qml'
}
