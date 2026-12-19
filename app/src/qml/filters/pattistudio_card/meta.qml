/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioCard'
    name: qsTr('Info Card')
    keywords: qsTr('card info box panel header border gaming toolkit cheap mid expensive', 'search keywords for the Info Card video filter') + ' card #rgba'
    mlt_service: 'pattistudio_card'
    qml: 'ui.qml'
    icon: 'icon.webp'
}
