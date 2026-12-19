/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioFogDrift'
    name: qsTr('Fog Drift')
    keywords: qsTr('fog mist smoke haze atmosphere drifting cloud cinematic', 'search keywords for the Fog Drift video filter') + ' fog mist smoke haze atmosphere #rgba'
    mlt_service: 'pattistudio_fogdrift'
    qml: 'ui.qml'
    icon: 'icon.webp'

    keyframes {
        allowAnimateIn: true
        allowAnimateOut: true
        simpleProperties: ['opacity']
        parameters: [
            Parameter {
                name: qsTr('Amount')
                property: 'amount'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Opacity')
                property: 'opacity'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Speed')
                property: 'speed'
                isCurve: true
                minimum: 0
                maximum: 5
            },
            Parameter {
                name: qsTr('Top')
                property: 'top'
                isCurve: true
                minimum: 0
                maximum: 1
            },
            Parameter {
                name: qsTr('Bottom')
                property: 'bottom'
                isCurve: true
                minimum: 0
                maximum: 1
            }
        ]
    }
}
