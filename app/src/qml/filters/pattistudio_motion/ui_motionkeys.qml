/*
 * Copyright (c) 2026 Patti'studio contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Patti'studio: panel of the animated movement that cut transitions and
// one-click presets add. The movement itself is in keyframes (Keyframes
// panel); here it can only be switched off or removed.
Item {
    width: 350
    height: 70

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr('Zoom and shake movement from a transition or a preset. Its keyframes are in the Keyframes panel; remove this effect to take the movement out.')
        }
    }
}
