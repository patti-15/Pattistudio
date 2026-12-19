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

#ifndef ANIMATEDOUTLINE_H
#define ANIMATEDOUTLINE_H

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QPolygonF>
#include <QSize>
#include <QString>

// Patti'studio: animated frames that follow the outline of a picture (a logo
// or a cut-out character with transparency): crackling lightning or a neon
// line with light chasing round it. The animation is written as a looping
// Lottie file, played by MLT's glaxnimate producer like the other overlays,
// so it goes on a track above the picture and lines up with it.
namespace AnimatedOutline {

struct Style
{
    QString id;   ///< "electric" or "neon"
    QString name; ///< shown on the card
    QColor color;
};

/// The styles offered in the Effects panel, e.g. {"electric:#4db0ff", "Electric Outline"}.
QList<QPair<QString, QString>> presets();
Style styleFor(const QString &key);

/// Outer outlines (and holes) of the opaque part of `image`, in the
/// image's pixels, largest first. A picture without transparency gives
/// its rectangle.
QList<QPolygonF> outlines(const QImage &image, int maxContours = 12);

/// Where a picture of `imageSize` lands in a frame of `frameSize` when it
/// is fitted inside and centred (how a still is shown by default).
QRectF fittedRect(const QSize &imageSize, const QSize &frameSize);

/// The Lottie document for `outlines` (frame coordinates) in `frameSize`.
QJsonObject lottie(const QList<QPolygonF> &outlines, const QSize &frameSize, const Style &style,
                   quint32 seed = 7);

/// Reads `imagePath`, writes the animation next to the other generated
/// files and returns its path, or an empty string with `error` set.
QString write(const QString &imagePath, const QString &styleKey, const QSize &frameSize,
              QString *error);

/// The same round the edge of the whole picture (for a video clip).
QString writeFrameEdge(const QString &styleKey, const QSize &frameSize, QString *error);

} // namespace AnimatedOutline

#endif // ANIMATEDOUTLINE_H
