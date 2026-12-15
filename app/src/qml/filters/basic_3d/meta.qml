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
import org.shotcut.qml

// Patti'studio: Premiere-style Basic 3D (swivel, tilt, distance) built on the
// frei0r Corner Pin plugin; ui.qml projects the four frame corners.
Metadata {
    type: Metadata.Filter
    name: qsTr('Basic 3D')
    keywords: qsTr('3d perspective swivel tilt rotate distance', 'search keywords for the Basic 3D video filter') + ' basic 3d #rgba'
    mlt_service: 'frei0r.c0rners'
    objectName: 'basic3d'
    qml: 'ui.qml'
    icon: 'icon.webp'
    keyframes {
        parameters: [
            Parameter {
                name: qsTr('3D Pose')
                property: 'shotcut:swivel'
                gangedProperties: ['shotcut:tilt', 'shotcut:distance', '0', '1', '2', '3', '4', '5', '6', '7']
                isCurve: false
            }
        ]
    }
}
