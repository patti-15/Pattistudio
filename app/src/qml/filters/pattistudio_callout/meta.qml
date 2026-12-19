/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioCallout'
    name: qsTr('Callout')
    keywords: qsTr('callout label annotation pointer anchor line text box explain gaming toolkit', 'search keywords for the Callout video filter') + ' callout #rgba'
    mlt_service: 'pattistudio_callout'
    qml: 'ui.qml'
    vui: 'vui.qml'
    icon: 'icon.webp'

    keyframes {
        allowAnimateIn: false
        allowAnimateOut: false
        simpleProperties: ['anchor_x', 'anchor_y', 'box_x', 'box_y', 'opacity']
        parameters: [
            Parameter {
                name: qsTr('Target X')
                property: 'anchor_x'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Target Y')
                property: 'anchor_y'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Box X')
                property: 'box_x'
                isCurve: true
                minimum: -0.5
                maximum: 1.5
            },
            Parameter {
                name: qsTr('Box Y')
                property: 'box_y'
                isCurve: true
                minimum: -0.5
                maximum: 1.5
            },
            Parameter {
                name: qsTr('Opacity')
                property: 'opacity'
                isCurve: true
                minimum: 0
                maximum: 1
            }
        ]
    }
}
