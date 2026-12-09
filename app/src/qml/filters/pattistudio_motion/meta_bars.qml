import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioBars'
    name: qsTr('Cinematic Bars')
    keywords: qsTr('cinematic bars letterbox movie widescreen black trend', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtcrop'
    qml: 'ui_bars.qml'
}
