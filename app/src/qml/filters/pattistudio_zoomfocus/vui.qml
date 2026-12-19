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
import Shotcut.Controls as Shotcut

// Patti'studio Zoom Focus: the box is shown only while "Edit Focus Box" is on,
// because then the player shows the whole, unzoomed frame.
Shotcut.TextFilterVui {
    id: vui

    rectProperty: 'pattistudio.focus'
    visible: filter.get('_pattistudio.editing') === '1'

    Connections {
        function onChanged() {
            vui.visible = filter.get('_pattistudio.editing') === '1';
        }

        target: filter
    }
}
