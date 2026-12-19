import QtQuick
import org.shotcut.qml

// Patti'studio: the zoom / shake movement of a cut transition or of a
// one-click preset (Critical Hit, Zoom Blur In, ...). It is a qtblend filter,
// which costs nothing on the frames where the picture is untouched, so a clip
// with a cut transition plays as fast as one without it outside the cut.
Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioMotionKeys'
    name: qsTr('Motion (Animated)')
    keywords: qsTr('motion zoom shake animated keyframes transition preset', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_motionkeys.qml'
    isHidden: true
    allowMultiple: true

    keyframes {
        allowAnimateIn: false
        allowAnimateOut: false
        parameters: [
            Parameter {
                name: qsTr('Position / Size')
                property: 'rect'
                isRectangle: true
            }
        ]
    }
}
