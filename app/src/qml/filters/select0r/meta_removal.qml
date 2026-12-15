// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.shotcut.qml

Metadata {
    type: Metadata.Filter
    objectName: 'pattiGreenRemoval'
    name: qsTr('Green Screen Removal')
    keywords: 'green screen removal greenscreen chroma key blue color remove background transparent yeşil ekran #rgba #10bit'
    mlt_service: 'frei0r.select0r'
    qml: 'ui.qml'
    allowMultiple: true
    icon: 'icon.webp'
}
