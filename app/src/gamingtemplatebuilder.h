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

#ifndef GAMINGTEMPLATEBUILDER_H
#define GAMINGTEMPLATEBUILDER_H

#include <QColor>
#include <QList>
#include <QRectF>
#include <QString>

// Patti'studio Gaming Toolkit: the timeline parts templates are made of.
// Each returns MLT XML for one clip with ordinary Shotcut filters (Size,
// Position & Rotate, Crop, Text: Simple, Timer, Fade In), so every part
// stays editable in Effect Controls. Rectangles are normalized (0..1 of
// the frame); text sizes are pixels at 1080p and scale with the project.
namespace GamingTemplates::Builder {

struct Layer
{
    QString name;  ///< track name
    QString xml;   ///< one clip
    int start = 0; ///< frames after the playhead
};

struct Text
{
    QString text;
    QRectF area;
    QString font;
    int size = 48;
    int weight = 700;
    QColor color{255, 255, 255};
    QString halign = "left";
    QString valign = "top";
    double dy = 0; ///< extra vertical offset (fraction of the frame height)
};
using Texts = QList<Text>;

struct TimerText
{
    bool show = true;
    QRectF area;
    QString font;
    int size = 80;
    double seconds = 0; ///< runs from the clip start for this long, then holds
    QString halign = "left";
    QString valign = "bottom";
};

/// The rectangle of a picture in `cell` zoomed round its centre and moved
/// by a fraction of the cell.
QRectF framing(const QRectF &cell, double zoom, double offsetX, double offsetY);

QString colorClip(const QColor &color, int frames, const QRectF &rect = QRectF(0, 0, 1, 1));
QString videoClip(const QString &path, int in, int frames, const QRectF &rect, double cropLeft,
                  double cropRight, double cropTop, double cropBottom);
/// The frame `frame` of `path` held for `frames` (a Freeze Frame clip), with
/// an optional finished look ("dim" or "gray") and a label.
QString freezeClip(const QString &path, int frame, int frames, const QRectF &rect, double cropLeft,
                   double cropRight, double cropTop, double cropBottom, const QString &look,
                   const QString &label, const QString &font, const QColor &labelColor);
QString infoClip(int frames, const Texts &texts, const TimerText &timer);
QString stillClip(const QString &path, int frames, const QRectF &rect, int fadeFrames = 0);
QString cardClip(const QColor &color, int frames, const QRectF &rect, const QColor &border, int borderPx,
                 const Texts &texts, int fadeFrames = 0);
QString resultsClip(const QColor &color, int frames, const Texts &texts, int fadeFrames);

/// New tracks (bottom part first) at the playhead, in one undo step.
/// Returns an error message or empty.
QString place(const QString &undoText, const QList<Layer> &layers);

} // namespace GamingTemplates::Builder

#endif // GAMINGTEMPLATEBUILDER_H
