/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioPath'
    name: qsTr('Animated Path')
    keywords: qsTr('route path line arrow draw map dungeon reveal gaming toolkit', 'search keywords for the Animated Path video filter') + ' animated path #rgba'
    mlt_service: 'pattistudio_path'
    qml: 'ui.qml'
    vui: 'vui.qml'
    icon: 'icon.webp'

    keyframes {
        allowAnimateIn: true
        allowAnimateOut: true
        simpleProperties: ['progress', 'width', 'opacity', 'outline_width', 'offset_x', 'offset_y', 'scale', 'rotation']
        parameters: [
            Parameter {
                name: qsTr('Reveal progress')
                property: 'progress'
                isCurve: true
                minimum: 0
                maximum: 100
                units: '%'
            },
            Parameter {
                name: qsTr('Stroke width')
                property: 'width'
                isCurve: true
                minimum: 0
                maximum: 120
            },
            Parameter {
                name: qsTr('Opacity')
                property: 'opacity'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Outline width')
                property: 'outline_width'
                isCurve: true
                minimum: 0
                maximum: 40
            },
            Parameter {
                name: qsTr('Position X')
                property: 'offset_x'
                isCurve: true
                minimum: -1
                maximum: 1
            },
            Parameter {
                name: qsTr('Position Y')
                property: 'offset_y'
                isCurve: true
                minimum: -1
                maximum: 1
            },
            Parameter {
                name: qsTr('Scale')
                property: 'scale'
                isCurve: true
                minimum: 0.05
                maximum: 5
            },
            Parameter {
                name: qsTr('Rotation')
                property: 'rotation'
                isCurve: true
                minimum: -360
                maximum: 360
                units: '°'
            }
        ]
    }
}
