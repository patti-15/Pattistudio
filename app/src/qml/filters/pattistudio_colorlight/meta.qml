/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioColorLight'
    name: qsTr('Color Light')
    keywords: qsTr('color light spotlight lamp glow coloured light pool rim backlight', 'search keywords for the Color Light video filter') + ' color light spotlight lamp glow #rgba'
    mlt_service: 'pattistudio_colorlight'
    qml: 'ui.qml'
    icon: 'icon.webp'

    keyframes {
        allowAnimateIn: true
        allowAnimateOut: true
        simpleProperties: ['intensity']
        parameters: [
            Parameter {
                name: qsTr('Intensity')
                property: 'intensity'
                isCurve: true
                minimum: 0
                maximum: 2
            },
            Parameter {
                name: qsTr('X')
                property: 'x'
                isCurve: true
                minimum: -0.5
                maximum: 1.5
            },
            Parameter {
                name: qsTr('Y')
                property: 'y'
                isCurve: true
                minimum: -0.5
                maximum: 1.5
            },
            Parameter {
                name: qsTr('Width')
                property: 'radius_x'
                isCurve: true
                minimum: 0
                maximum: 1.5
            },
            Parameter {
                name: qsTr('Height')
                property: 'radius_y'
                isCurve: true
                minimum: 0
                maximum: 1.5
            }
        ]
    }
}
