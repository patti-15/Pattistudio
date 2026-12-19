/*
 * Copyright (c) 2026 Patti'studio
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

#ifndef BRANDLOGO_H
#define BRANDLOGO_H

#include <QImage>
#include <QString>

// Patti'studio: the owner's logo, chosen once and shared with Pattimage
// (%LOCALAPPDATA%/PattiCreative/brand.json, {"logo": "<path>"}). The logo
// itself stays on the owner's computer; it is never bundled.
namespace BrandLogo {

QString path();               ///< the chosen logo, or empty
void setPath(const QString &path);

/// A logo on a plain background gets the background around it keyed out
/// (parts inside the logo and glows stay); a logo with transparency is
/// unchanged.
QImage keyed(const QImage &logo);

/// The file to put on the timeline: the logo itself, or a keyed copy next
/// to brand.json. Empty if the logo cannot be read.
QString preparedFile(const QString &logoPath);

} // namespace BrandLogo

#endif // BRANDLOGO_H
