// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioSnapIn'
    name: qsTr('Snap In')
    keywords: qsTr('cinematic featured camera snap in zoom impact shake motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_snapin.qml'
}
