import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioImpact'
    name: qsTr('Shake: Impact')
    keywords: qsTr('shake impact hit beat motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_impact.qml'
}
