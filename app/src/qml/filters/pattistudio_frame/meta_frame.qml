import QtQuick
import org.shotcut.qml

// Patti'studio: an animated frame (Neon / Electric Border or Outline) drawn
// round one clip. Added from the Effects panel (Logo chip) or by dragging
// a frame onto a clip; the looping Lottie plays over the clip.
Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioFrame'
    name: qsTr('Animated Frame')
    keywords: qsTr('animated frame border outline neon electric lightning glow', 'search keywords for the Animated Frame effect') + ' pattistudio'
    mlt_service: 'watermark'
    qml: 'ui_frame.qml'
    isClipOnly: true
    allowMultiple: true
    isGpuCompatible: false
    isHidden: true
}
