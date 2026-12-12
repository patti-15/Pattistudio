import QtQuick
import org.shotcut.qml

// Patti'studio: FFmpeg-based peak limiter. The upstream "Limiter" needs the
// swh LADSPA plugins, which the Windows build does not ship (CORE-004).
Metadata {
    type: Metadata.Filter
    isAudio: true
    name: qsTr("Peak Limiter")
    mlt_service: 'avfilter.alimiter'
    keywords: qsTr('dynamics range loudness clipping', 'search keywords for the Peak Limiter audio filter') + ' limiter peak'
    objectName: 'pattistudioPeakLimiter'
    qml: 'ui.qml'
}
