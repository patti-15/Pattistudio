import QtQuick
import org.shotcut.qml

// Patti'studio: Glow on the fast pattistudio_glow filter (a Gaussian glow
// worked out at reduced size, several times lighter than frei0r.glow and
// with no square edges). Same Blur scale, so it shares frei0r's panel.
Metadata {
    type: Metadata.Filter
    name: qsTr("Glow")
    keywords: qsTr('shine blur', 'search keywords for the Glow video filter') + ' glow bloom #rgba'
    mlt_service: "pattistudio_glow"
    qml: "ui_frei0r.qml"
    icon: 'icon.webp'
    gpuAlt: "movit.glow"
    help: 'https://forum.shotcut.org/t/glow-video-filter/12849/1'

    keyframes {
        allowAnimateIn: true
        allowAnimateOut: true
        simpleProperties: ['0']
        parameters: [
            Parameter {
                name: qsTr('Blur')
                property: '0'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Strength')
                property: 'strength'
                isCurve: true
                minimum: 0
                maximum: 1
            }
        ]
    }
}
