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

#ifndef STATCARD_H
#define STATCARD_H

// Patti'studio: the "How good is it" stat card. A panel with a title, one row
// per stat (icon, label, a bar that fills to its value, a verdict badge) that
// is drawn with QPainter and saved as a PNG sequence the timeline plays.
// Everything on it is a setting, so the card can be edited and rendered again.

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QRectF>
#include <QSize>
#include <QString>

class QPainter;

namespace StatCard {

struct Row
{
    QString icon;  ///< an emoji or other text, or the path of an image file
    QString label;
    int value{50}; ///< 0 to 100, how far the bar fills
    int verdict{0}; ///< -3..3 arrows down/up, 0 a neutral dot, 99 none
    int from{0};   ///< where the bar starts, e.g. the "before" value
    QColor color;  ///< the bar color of this row; invalid uses the card's
};

enum Verdict { NoVerdict = 99 };

struct Card
{
    QString title;
    QString headerIcon; ///< emoji, text or image path; empty for none
    QString fontFamily;
    QColor textColor;
    QColor titleColor;
    QColor titleBoxColor;
    QColor panelColor;
    QColor borderColor;
    QColor iconBoxColor;
    QColor barTrackColor;
    QColor barFillColor;
    QColor upColor;
    QColor downColor;
    QString barEffect; ///< solid, gradient, glow, stripes, shine, liquid
    bool bounce{true}; ///< bars spring past their value and settle
    bool ticks{true};
    bool showValue{false};
    bool panelFill{true}; ///< false while a layer is clipped to the card
    int radius{14};
    double fillSeconds{0.9};
    double staggerSeconds{0.15};
    double durationSeconds{5.0};
    double scale{1.0};
    QString position; ///< center, left, right
    QList<Row> rows;

    static Card defaults();
    QJsonObject toJson() const;
    static Card fromJson(const QJsonObject &json);
};

QStringList barEffects();
QString barEffectName(const QString &effect);
/// Seconds until every bar is full and every badge is in place.
double animationSeconds(const Card &settings);
/// Whether the card still moves after its fill animation.
bool isAnimatedAfterFill(const Card &settings);
/// How far a bar has moved from its start to its value (0..1, more while
/// it springs past it) this many seconds after it started.
double fillProgress(const Card &settings, double seconds);
/// Where the panel sits in a frame of this size.
QRectF panelRect(const Card &settings, const QSize &frame);
void paint(QPainter &painter, const Card &settings, const QSize &frame, double seconds);
QImage renderFrame(const Card &settings, const QSize &frame, double seconds);
/// The panel shape alone, opaque inside: the mask for a clipped layer.
QImage renderMask(const Card &settings, const QSize &frame);

} // namespace StatCard

#endif // STATCARD_H
