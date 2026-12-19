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
// Every part has its own size, style, effect and entrance animation, so the
// card can be edited and rendered again.

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QPair>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>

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
    bool highlight{false}; ///< the key stat: its bar flashes and glows once it is full
    int valueB{50}; ///< comparison cards: the second side's value (value is the first's)
    int valueC{50}; ///< comparison cards: the third side's value
};

enum Verdict { NoVerdict = 99 };

/// The badge for a Before/After change: 2 (double up) when `value` is above
/// `before`, -2 (double down) when below, 0 (neutral dot) when equal.
inline int verdictForChange(int before, int value)
{
    return value > before ? 2 : value < before ? -2 : 0;
}

struct TextStyle
{
    QString font;
    double size{100.0}; ///< percent of the default size
    int weight{600};
    bool italic{false};
    bool upper{false};
    double spacing{0.0}; ///< extra letter spacing, percent
    QColor color{Qt::white};
    QColor outline{QColor(0, 0, 0, 220)};
    double outlineWidth{0.0};
    bool shadow{true};
    QString effect{"none"}; ///< none, glow, gradient, shine
    QColor effectColor{QColor("#ffd34d")};
    QString align{"center"}; ///< left, center, right

    QJsonObject toJson() const;
    void fromJson(const QJsonObject &json);
};

/// How a part comes in: none, fade, slideLeft, slideRight, slideUp,
/// slideDown, pop, zoom, flip, typewriter (text only; others fade).
struct Animation
{
    QString type{"none"};
    double delay{0.0};
    double duration{0.4};

    QJsonObject toJson() const;
    void fromJson(const QJsonObject &json);
};

using Score = QPair<int, int>;

struct Card
{
    /// stats (bars per stat), versus (2-3 sides compared), verdict (a tier
    /// or a yes/no), match (player vs player with a score), guest (a name strip)
    QString kind{"stats"};
    QString title;
    QString headerIcon; ///< emoji, text or image path; empty for none
    TextStyle titleStyle;
    TextStyle labelStyle;
    TextStyle valueStyle;

    // Panel
    QColor panelColor;
    QColor borderColor;
    QString panelEffect; ///< none, shadow, gradient, glass, arena, metal
    /// The glow of the metal panel and the tint of its light pass;
    /// invalid uses the border color.
    QColor accentColor;
    QString panelImage;  ///< an image that fills the panel, empty for none
    double panelImageOpacity{100.0}; ///< percent
    double panelWidth{100.0}; ///< percent
    double padding{100.0};    ///< percent
    double borderWidth{3.0};
    int radius{14};
    bool panelFill{true}; ///< false while a layer is clipped to the card

    // Title box
    bool titleBox{true};
    QColor titleBoxColor;
    double titleHeight{100.0}; ///< percent

    // Icons
    QColor iconBoxColor;
    QString iconShape;  ///< rounded, square, circle, none (no box)
    QString iconEffect; ///< none, glow, shadow, pulse, float
    double iconSize{100.0}; ///< percent

    // Bars
    QColor barTrackColor;
    QColor barFillColor;
    QString barEffect; ///< liquid, glow, solid, gradient, stripes, shine, segments
    double barHeight{100.0}; ///< percent
    int barRadius{3};
    double barBorder{1.5};
    bool bounce{true}; ///< bars spring past their value and settle
    bool ticks{true};
    int tickCount{10};
    bool showValue{false};
    QString valuePrefix;
    QString valueSuffix; ///< e.g. "%"
    int valueMax{100};   ///< the number shown for a full bar, e.g. 10
    double fillSeconds{0.9};
    double staggerSeconds{0.15};
    /// Before/After: a thin trace stays at each row's old level, a gain
    /// fills in the up color, a loss turns the down color and retracts,
    /// and a signed difference (+0.5, -1.0, 0.0) shows by the badge.
    bool showChange{false};
    /// An open poll: every value reads "?.?" over an empty bar, and no
    /// badges show. For a card that waits for the community's votes.
    bool hiddenValues{false};
    /// One light pass across the panel once every bar is full.
    bool panelShine{false};

    // Badges
    QColor upColor;
    QColor downColor;
    QString badgeEffect; ///< none, glow, pulse, bounce
    double badgeSize{100.0}; ///< percent

    // Layout
    double rowSpacing{100.0}; ///< percent
    double durationSeconds{5.0};
    double scale{1.0};
    QString position; ///< center, left, right

    // Entrance animations
    Animation panelAnim;
    Animation titleAnim;
    Animation iconAnim;
    Animation labelAnim;
    Animation badgeAnim;
    Animation exitAnim; ///< plays at the end of the clip, backwards


    QList<Row> rows;

    // Comparison (versus)
    QStringList sides;     ///< 2 or 3 names, e.g. Bow, Crossbow
    QStringList sideIcons; ///< one icon per side
    QList<QColor> sideColors;
    bool showWinner{true};

    // Verdict
    QString tier;        ///< S, A, B, C, D, F or any short text; empty for none
    QString verdictText; ///< e.g. WORTH IT!
    QString subtitle;    ///< a line under it; the guest's role on a name strip
    bool verdictGood{true}; ///< the verdict stamp in the up (true) or down color

    // Match
    QString playerA, playerB;
    QString teamA, teamB;
    QString iconA, iconB;
    int scoreA{0}, scoreB{0};
    QString roundLabel; ///< e.g. PART 3 - FINAL
    int winner{0};      ///< 0 none yet, 1 player A, 2 player B

    // Patti'studio: absolute scores at source-relative microseconds. The
    // initial pair is scoreA/scoreB. Only an explicit edit at zero changes it.
    QMap<qint64, Score> scores;
    QString scoreMotion{"pop"};
    QString separator{"-"};
    double scoreSeconds{0.36};
    double insetX{0.0}, insetY{0.0};
    double panelOpacity{95.0};
    bool scoreFlash{true};
    Score scoreAt(qint64 us) const;
    void setScore(qint64 us, Score value);

    // Guest name strip
    QString tag; ///< the small word over the name, e.g. WITH

    static Card defaults();
    /// The starting card of a kind (stats, versus, verdict, match, guest).
    static Card defaultsFor(const QString &kind);
    QJsonObject toJson() const;
    static Card fromJson(const QJsonObject &json);
};

/// Built-in looks: (id, name). A theme changes colors and effects only.
QList<QPair<QString, QString>> themes();
/// The kinds of card, with their names for the user.
QList<QPair<QString, QString>> kinds();
/// The color of a tier letter (S gold, A green, B blue...).
QColor tierColor(const QString &tier);
void applyTheme(Card &card, const QString &theme);
/// The style of a card without its content (title, icon, stats, length).
QJsonObject styleJson(const Card &card);
void applyStyle(Card &card, const QJsonObject &style);
/// Whether frames are needed for the whole clip, not just the entrance.
bool needsFullLength(const Card &settings);

QStringList barEffects();
QString barEffectName(const QString &effect);
/// (value, name) pairs for the choices of each kind of setting.
QList<QPair<QString, QString>> animationTypes();
QList<QPair<QString, QString>> textEffects();
QList<QPair<QString, QString>> iconEffects();
QList<QPair<QString, QString>> iconShapes();
QList<QPair<QString, QString>> badgeEffects();
QList<QPair<QString, QString>> panelEffects();
/// Seconds until every part is in place and every bar has settled.
double animationSeconds(const Card &settings);
/// Whether the card still moves after its entrance (waves, pulses, shine).
bool isAnimatedAfterFill(const Card &settings);
/// Every idle motion repeats within this many seconds.
constexpr double kLoopSeconds = 5.0;
/// When the entrance is over and the idle loop can start.
double loopStartSeconds(const Card &settings);
/// The length of the idle loop: kLoopSeconds, or 0 when nothing moves.
double loopSeconds(const Card &settings);
/// How far a bar has moved from its start to its value (0..1, more while
/// it springs past it) this many seconds after it started.
double fillProgress(const Card &settings, double seconds);
/// Where the panel sits in a frame of this size.
QRectF panelRect(const Card &settings, const QSize &frame);
bool samePanelMask(const Card &a, const Card &b, const QSize &frame);
void paint(QPainter &painter, const Card &settings, const QSize &frame, double seconds);
QImage renderFrame(const Card &settings, const QSize &frame, double seconds);
/// The panel shape alone, opaque inside: the mask for a clipped layer.
QImage renderMask(const Card &settings, const QSize &frame);
bool saveMask(const Card &settings, const QSize &frame, const QString &path);
QString scoreboardResource(const Card &card, const QSize &size, double fps, const QString &root);

} // namespace StatCard

#endif // STATCARD_H
