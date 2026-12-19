import QtQuick
import org.shotcut.qml

// Patti'studio: hidden from the menu (the Glow there is pattistudio_glow,
// meta_pattistudio.qml); still opens frei0r glows in older projects.
Metadata {
    type: Metadata.Filter
    name: qsTr("Glow")
    keywords: qsTr('shine blur', 'search keywords for the Glow video filter') + ' glow #rgba'
    mlt_service: "frei0r.glow"
    qml: "ui_frei0r.qml"
    icon: 'icon.webp'
    gpuAlt: "movit.glow"
    isHidden: true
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
            }
        ]
    }
}
