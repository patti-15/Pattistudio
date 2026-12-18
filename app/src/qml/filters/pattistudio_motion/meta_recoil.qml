// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattistudioRecoil'
    name: qsTr('Recoil Hit')
    keywords: qsTr('cinematic featured camera recoil hit zoom impact shake motion', 'search keywords for a motion effect') + ' pattistudio'
    mlt_service: 'qtblend'
    qml: 'ui_recoil.qml'
}
