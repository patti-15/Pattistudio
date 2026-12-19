/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioRuneCircle'
    name: qsTr('Rune Circle')
    keywords: qsTr('rune circle magic circle sigil summoning arcane glyph ring rotating seal', 'search keywords for the Rune Circle video filter') + ' rune magic circle sigil arcane ring #rgba'
    mlt_service: 'pattistudio_runecircle'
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
                maximum: 3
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
                name: qsTr('Tilt')
                property: 'tilt'
                isCurve: true
                minimum: 0
                maximum: 80
            }
        ]
    }
}
