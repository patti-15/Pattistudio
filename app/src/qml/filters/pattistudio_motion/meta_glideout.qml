// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioGlideOut'
    name: qsTr('Glide Out')
    keywords: qsTr('cinematic featured camera glide out arc pan drift motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_glideout.qml'
}
