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

#ifndef GAMINGTEMPLATES_H
#define GAMINGTEMPLATES_H

#include <QColor>
#include <algorithm>
#include <QJsonObject>
#include <QList>
#include <QRectF>
#include <QString>
#include <QStringList>

// Patti'studio Gaming Toolkit templates (owner spec 2026-12-18): Head to
// Head and Cheap / Mid / Expensive. A template is built as ordinary,
// separately editable timeline parts (video clips with Size / Position and
// Crop, text and timer filters, still pictures, a results card) on their
// own tracks, in one undo step. Settings are saved for the next video.
namespace GamingTemplates {

struct Player
{
    QString video;      ///< gameplay recording
    double start = 0;   ///< seconds into the recording where the race starts
    double end = 0;     ///< seconds where the player finishes
    QString name;
    QString detail;     ///< character or class
    QString picture;    ///< optional character picture
    QString icon;       ///< optional class icon
    QColor color{224, 31, 61};
    // Framing in the player's half: crop (percent of each side) and a zoom /
    // offset inside the half (1 = fit). The picture is never stretched.
    double cropLeft = 0, cropRight = 0, cropTop = 0, cropBottom = 0;
    double zoom = 1, offsetX = 0, offsetY = 0;
    bool showName = true, showDetail = true, showTimer = true;

    double raceSeconds() const { return std::max(0.0, end - start); }
    QJsonObject toJson() const;
    static Player fromJson(const QJsonObject &o);
};

struct Style
{
    QString font = "Segoe UI";
    int nameSize = 64;   ///< pixels at 1080p
    int detailSize = 40;
    int timerSize = 84;
    QString textPosition = "top"; ///< top or bottom of each half
    QColor background{16, 16, 20};
    QColor divider{224, 31, 61};
    int dividerWidth = 6;
    QJsonObject toJson() const;
    static Style fromJson(const QJsonObject &o);
};

struct HeadToHead
{
    Player a, b;
    Style style;
    QString layout = "side"; ///< side (left | right) or stacked (top / bottom)
    QString finished = "dim"; ///< none, dim or gray: look of a finished player's held frame
    QString finishedText = "FINISHED";
    bool results = true;
    double resultsSeconds = 5;
    double fadeSeconds = 0.5;
    int winner = -1; ///< -1 automatic, 0 = A, 1 = B
    QString resultsTitle = "RESULTS";

    double raceSeconds() const { return std::max(a.raceSeconds(), b.raceSeconds()); }
    int autoWinner() const;
    QJsonObject toJson() const;
    static HeadToHead fromJson(const QJsonObject &o);
};

/// "02:14.35" for 134.35 seconds.
QString formatTime(double seconds);
/// "+7.45 s"
QString formatDifference(double seconds);

/// Puts the template on the timeline at the playhead (one undo step).
/// Returns an error message, or empty on success.
QString build(const HeadToHead &h);

/// Saved settings: the last used ones and named presets.
HeadToHead lastHeadToHead();
void saveLastHeadToHead(const HeadToHead &h);
QStringList presetNames(const QString &kind);
QJsonObject loadPreset(const QString &kind, const QString &name);
void savePreset(const QString &kind, const QString &name, const QJsonObject &o);
void removePreset(const QString &kind, const QString &name);

} // namespace GamingTemplates

#endif // GAMINGTEMPLATES_H
