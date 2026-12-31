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
#include <QPair>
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
    // Patti'studio: the backplate design is independent of the source cuts.
    QString look = "arena";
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

// Cheap / Mid / Expensive: three builds compared. Every field is optional.
struct TierItem
{
    QString category;        ///< "Cheap", "Mid", "Expensive" (editable)
    QColor color;            ///< category color
    QString media;           ///< a video or a picture of the build in action
    double mediaStart = 0;   ///< seconds into a video
    double cropLeft = 0, cropRight = 0, cropTop = 0, cropBottom = 0; ///< percent
    double zoom = 1, offsetX = 0, offsetY = 0;
    QString character;
    QString className;
    QString characterImage;
    QString equipmentImage;  ///< a screenshot of the gear
    QString price;           ///< a number or any text ("12.5k", "Free")
    QList<QPair<QString, QString>> stats; ///< user-defined, like {"Damage", "1,240"}

    bool isVideo() const;
    QJsonObject toJson() const;
    static TierItem fromJson(const QJsonObject &o, int index);
};

struct Tiers
{
    TierItem items[3];
    QString layout = "triple"; ///< triple, sequential or cards
    double seconds = 8;        ///< whole template (triple, cards) or each build (sequential)
    QString font = "Segoe UI";
    int titleSize = 56;        ///< category, pixels at 1080p
    int textSize = 34;
    QString align = "center";  ///< left, center or right text in the cards
    QColor background{16, 16, 20};
    QColor cardColor{27, 27, 31};
    double cardOpacity = 0.92;
    QString borderColor = "category"; ///< "category" or a color
    int borderWidth = 3;
    double cardScale = 1;      ///< card size
    double spacing = 0.03;     ///< gap between columns, fraction of the width
    QString priceFormat = "{price}"; ///< e.g. "{price} gold" or "$ {price}"
    QString intro = "slide";   ///< none, fade, slide or zoom
    double introSeconds = 0.5;
    QString outro = "fade";
    double outroSeconds = 0.4;

    QJsonObject toJson() const;
    static Tiers fromJson(const QJsonObject &o);
};

/// "{price} gold" with 1200 -> "1200 gold". Empty price gives empty text.
QString formatPrice(const QString &format, const QString &price);

/// "02:14.35" for 134.35 seconds.
QString formatTime(double seconds);
/// "+7.45 s"
QString formatDifference(double seconds);

/// Puts the template on the timeline at the playhead (one undo step).
/// Returns an error message, or empty on success.
QString build(const HeadToHead &h);
QString build(const Tiers &t);

/// Saved settings: the last used ones and named presets.
HeadToHead lastHeadToHead();
void saveLastHeadToHead(const HeadToHead &h);
Tiers lastTiers();
void saveLastTiers(const Tiers &t);
QStringList presetNames(const QString &kind);
QJsonObject loadPreset(const QString &kind, const QString &name);
void savePreset(const QString &kind, const QString &name, const QJsonObject &o);
void removePreset(const QString &kind, const QString &name);

} // namespace GamingTemplates

#endif // GAMINGTEMPLATES_H
