/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioParticles'
    name: qsTr('Particles')
    keywords: qsTr('particles embers sparks dust snow magic motes fire glitter atmosphere', 'search keywords for the Particles video filter') + ' particles embers sparks dust snow magic #rgba'
    mlt_service: 'pattistudio_particles'
    qml: 'ui.qml'
    icon: 'icon.webp'

    keyframes {
        allowAnimateIn: true
        allowAnimateOut: true
        simpleProperties: ['opacity']
        parameters: [
            Parameter {
                name: qsTr('Opacity')
                property: 'opacity'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Size')
                property: 'size'
                isCurve: true
                minimum: 0
                maximum: 40
            },
            Parameter {
                name: qsTr('Speed')
                property: 'speed'
                isCurve: true
                minimum: 0
                maximum: 10
            },
            Parameter {
                name: qsTr('Left')
                property: 'area_x'
                isCurve: true
                minimum: -0.5
                maximum: 1.5
            },
            Parameter {
                name: qsTr('Top')
                property: 'area_y'
                isCurve: true
                minimum: -0.5
                maximum: 1.5
            }
        ]
    }
}
