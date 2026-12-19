/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioSideFade'
    name: qsTr('Side Fade')
    keywords: qsTr('side fade gradient darken one side edge darken background room for text character dim', 'search keywords for the Side Fade video filter') + ' side fade gradient darken #rgba'
    mlt_service: 'pattistudio_sidefade'
    qml: 'ui.qml'
    icon: 'icon.webp'

    keyframes {
        allowAnimateIn: true
        allowAnimateOut: true
        simpleProperties: ['darkness']
        parameters: [
            Parameter {
                name: qsTr('Darkness')
                property: 'darkness'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Start')
                property: 'start'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('End')
                property: 'end'
                isCurve: true
                minimum: 0
                maximum: 1
            }
        ]
    }
}
