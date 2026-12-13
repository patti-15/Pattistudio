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

#include "statcard.h"

#include <algorithm>

#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QJsonArray>
#include <QLinearGradient>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QtMath>

#include <cmath>

namespace StatCard {

// The card is laid out in design units: a 1080-line frame at scale 1 and
// every size at 100 %.
static const double kWidth = 520;
static const double kPad = 22;
static const double kHeaderH = 84;
static const double kIconSize = 60;
static const double kBarH = 60;
static const double kBadgeSize = 56;
static const double kRowGap = 14;
static const double kTitlePx = 52;
static const double kLabelPx = 30;

static QString tr(const char *text)
{
    return QCoreApplication::translate("StatCard", text);
}

static QString colorName(const QColor &color)
{
    return color.name(color.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb);
}

static QColor readColor(const QJsonObject &json, const char *key, const QColor &fallback)
{
    const QColor c(json.value(key).toString());
    return c.isValid() ? c : fallback;
}

QJsonObject TextStyle::toJson() const
{
    QJsonObject json;
    json["font"] = font;
    json["size"] = size;
    json["weight"] = weight;
    json["italic"] = italic;
    json["upper"] = upper;
    json["spacing"] = spacing;
    json["color"] = colorName(color);
    json["outline"] = colorName(outline);
    json["outlineWidth"] = outlineWidth;
    json["shadow"] = shadow;
    json["effect"] = effect;
    json["effectColor"] = colorName(effectColor);
    json["align"] = align;
    return json;
}

void TextStyle::fromJson(const QJsonObject &json)
{
    font = json.value("font").toString(font);
    size = json.value("size").toDouble(size);
    weight = json.value("weight").toInt(weight);
    italic = json.value("italic").toBool(italic);
    upper = json.value("upper").toBool(upper);
    spacing = json.value("spacing").toDouble(spacing);
    color = readColor(json, "color", color);
    outline = readColor(json, "outline", outline);
    outlineWidth = json.value("outlineWidth").toDouble(outlineWidth);
    shadow = json.value("shadow").toBool(shadow);
    effect = json.value("effect").toString(effect);
    effectColor = readColor(json, "effectColor", effectColor);
    align = json.value("align").toString(align);
}

QJsonObject Animation::toJson() const
{
    QJsonObject json;
    json["type"] = type;
    json["delay"] = delay;
    json["duration"] = duration;
    return json;
}

void Animation::fromJson(const QJsonObject &json)
{
    type = json.value("type").toString(type);
    delay = json.value("delay").toDouble(delay);
    duration = json.value("duration").toDouble(duration);
}

Card Card::defaults()
{
    Card s;
    s.title = QStringLiteral("AFTER");
    s.headerIcon = QStringLiteral("🏹");
    const QString font = QStringLiteral("Bahnschrift");
    s.titleStyle.font = font;
    s.titleStyle.weight = 700;
    s.titleStyle.upper = true;
    s.titleStyle.spacing = 4;
    s.labelStyle.font = font;
    s.labelStyle.weight = 600;
    s.valueStyle.font = font;
    s.valueStyle.weight = 700;
    s.valueStyle.align = QStringLiteral("right");
    s.panelColor = QColor("#76797f");
    s.borderColor = QColor("#c9cbd0");
    s.panelEffect = QStringLiteral("shadow");
    s.titleBoxColor = QColor("#55585f");
    s.iconBoxColor = QColor("#55585f");
    s.iconShape = QStringLiteral("rounded");
    s.iconEffect = QStringLiteral("none");
    s.barTrackColor = QColor(30, 31, 35, 190);
    s.barFillColor = QColor("#f2b632");
    s.barEffect = QStringLiteral("liquid");
    s.upColor = QColor("#3ddc5a");
    s.downColor = QColor("#ff4b4b");
    s.badgeEffect = QStringLiteral("glow");
    s.position = QStringLiteral("center");
    s.panelAnim = {QStringLiteral("pop"), 0.0, 0.35};
    s.titleAnim = {QStringLiteral("slideDown"), 0.0, 0.4};
    s.iconAnim = {QStringLiteral("pop"), 0.0, 0.35};
    s.labelAnim = {QStringLiteral("fade"), 0.1, 0.35};
    s.badgeAnim = {QStringLiteral("pop"), 0.0, 0.3};
    s.rows = {{QStringLiteral("⚔️"), QStringLiteral("Arena"), 90, 2, 0, QColor()},
              {QStringLiteral("🛡️"), QStringLiteral("Survivability"), 88, 2, 0, QColor()},
              {QStringLiteral("👥"), QStringLiteral("Group Fights"), 88, 2, 0, QColor()},
              {QStringLiteral("🆚"), QStringLiteral("1v1s"), 88, 2, 0, QColor()},
              {QStringLiteral("💀"), QStringLiteral("PvE"), 92, 0, 0, QColor()}};
    return s;
}

QJsonObject Card::toJson() const
{
    QJsonObject json;
    json["version"] = 2;
    json["title"] = title;
    json["headerIcon"] = headerIcon;
    json["titleStyle"] = titleStyle.toJson();
    json["labelStyle"] = labelStyle.toJson();
    json["valueStyle"] = valueStyle.toJson();
    json["panelColor"] = colorName(panelColor);
    json["borderColor"] = colorName(borderColor);
    json["panelEffect"] = panelEffect;
    json["panelImage"] = panelImage;
    json["panelImageOpacity"] = panelImageOpacity;
    json["panelWidth"] = panelWidth;
    json["padding"] = padding;
    json["borderWidth"] = borderWidth;
    json["radius"] = radius;
    json["panelFill"] = panelFill;
    json["titleBox"] = titleBox;
    json["titleBoxColor"] = colorName(titleBoxColor);
    json["titleHeight"] = titleHeight;
    json["iconBoxColor"] = colorName(iconBoxColor);
    json["iconShape"] = iconShape;
    json["iconEffect"] = iconEffect;
    json["iconSize"] = iconSize;
    json["barTrackColor"] = colorName(barTrackColor);
    json["barFillColor"] = colorName(barFillColor);
    json["barEffect"] = barEffect;
    json["barHeight"] = barHeight;
    json["barRadius"] = barRadius;
    json["barBorder"] = barBorder;
    json["bounce"] = bounce;
    json["ticks"] = ticks;
    json["tickCount"] = tickCount;
    json["showValue"] = showValue;
    json["valuePrefix"] = valuePrefix;
    json["valueSuffix"] = valueSuffix;
    json["valueMax"] = valueMax;
    json["fillSeconds"] = fillSeconds;
    json["staggerSeconds"] = staggerSeconds;
    json["upColor"] = colorName(upColor);
    json["downColor"] = colorName(downColor);
    json["badgeEffect"] = badgeEffect;
    json["badgeSize"] = badgeSize;
    json["rowSpacing"] = rowSpacing;
    json["durationSeconds"] = durationSeconds;
    json["scale"] = scale;
    json["position"] = position;
    json["panelAnim"] = panelAnim.toJson();
    json["titleAnim"] = titleAnim.toJson();
    json["iconAnim"] = iconAnim.toJson();
    json["labelAnim"] = labelAnim.toJson();
    json["badgeAnim"] = badgeAnim.toJson();
    json["exitAnim"] = exitAnim.toJson();
    QJsonArray rowsJson;
    for (const auto &row : rows) {
        QJsonObject r;
        r["icon"] = row.icon;
        r["label"] = row.label;
        r["value"] = row.value;
        r["verdict"] = row.verdict;
        r["from"] = row.from;
        if (row.color.isValid())
            r["color"] = colorName(row.color);
        if (row.highlight)
            r["highlight"] = true;
        rowsJson.append(r);
    }
    json["rows"] = rowsJson;
    return json;
}

Card Card::fromJson(const QJsonObject &json)
{
    Card s = defaults();
    s.title = json.value("title").toString(s.title);
    s.headerIcon = json.value("headerIcon").toString(s.headerIcon);
    // Version 1 had one font and two text colors.
    if (json.contains("fontFamily")) {
        const QString font = json.value("fontFamily").toString();
        s.titleStyle.font = s.labelStyle.font = s.valueStyle.font = font;
    }
    s.titleStyle.color = readColor(json, "titleColor", s.titleStyle.color);
    s.labelStyle.color = s.valueStyle.color = readColor(json, "textColor", s.labelStyle.color);
    s.titleStyle.fromJson(json.value("titleStyle").toObject());
    s.labelStyle.fromJson(json.value("labelStyle").toObject());
    s.valueStyle.fromJson(json.value("valueStyle").toObject());
    s.panelColor = readColor(json, "panelColor", s.panelColor);
    s.borderColor = readColor(json, "borderColor", s.borderColor);
    s.panelEffect = json.value("panelEffect").toString(s.panelEffect);
    s.panelImage = json.value("panelImage").toString(s.panelImage);
    s.panelImageOpacity = json.value("panelImageOpacity").toDouble(s.panelImageOpacity);
    s.panelWidth = json.value("panelWidth").toDouble(s.panelWidth);
    s.padding = json.value("padding").toDouble(s.padding);
    s.borderWidth = json.value("borderWidth").toDouble(s.borderWidth);
    s.radius = json.value("radius").toInt(s.radius);
    s.panelFill = json.value("panelFill").toBool(s.panelFill);
    s.titleBox = json.value("titleBox").toBool(s.titleBox);
    s.titleBoxColor = readColor(json, "titleBoxColor", s.titleBoxColor);
    s.titleHeight = json.value("titleHeight").toDouble(s.titleHeight);
    s.iconBoxColor = readColor(json, "iconBoxColor", s.iconBoxColor);
    s.iconShape = json.value("iconShape").toString(s.iconShape);
    s.iconEffect = json.value("iconEffect").toString(s.iconEffect);
    s.iconSize = json.value("iconSize").toDouble(s.iconSize);
    s.barTrackColor = readColor(json, "barTrackColor", s.barTrackColor);
    s.barFillColor = readColor(json, "barFillColor", s.barFillColor);
    s.barEffect = json.value("barEffect").toString(s.barEffect);
    s.barHeight = json.value("barHeight").toDouble(s.barHeight);
    s.barRadius = json.value("barRadius").toInt(s.barRadius);
    s.barBorder = json.value("barBorder").toDouble(s.barBorder);
    s.bounce = json.value("bounce").toBool(s.bounce);
    s.ticks = json.value("ticks").toBool(s.ticks);
    s.tickCount = json.value("tickCount").toInt(s.tickCount);
    s.showValue = json.value("showValue").toBool(s.showValue);
    s.valuePrefix = json.value("valuePrefix").toString(s.valuePrefix);
    s.valueSuffix = json.value("valueSuffix").toString(s.valueSuffix);
    s.valueMax = qMax(1, json.value("valueMax").toInt(s.valueMax));
    s.fillSeconds = json.value("fillSeconds").toDouble(s.fillSeconds);
    s.staggerSeconds = json.value("staggerSeconds").toDouble(s.staggerSeconds);
    s.upColor = readColor(json, "upColor", s.upColor);
    s.downColor = readColor(json, "downColor", s.downColor);
    s.badgeEffect = json.value("badgeEffect").toString(s.badgeEffect);
    s.badgeSize = json.value("badgeSize").toDouble(s.badgeSize);
    s.rowSpacing = json.value("rowSpacing").toDouble(s.rowSpacing);
    s.durationSeconds = json.value("durationSeconds").toDouble(s.durationSeconds);
    s.scale = json.value("scale").toDouble(s.scale);
    s.position = json.value("position").toString(s.position);
    s.panelAnim.fromJson(json.value("panelAnim").toObject());
    s.titleAnim.fromJson(json.value("titleAnim").toObject());
    s.iconAnim.fromJson(json.value("iconAnim").toObject());
    s.labelAnim.fromJson(json.value("labelAnim").toObject());
    s.badgeAnim.fromJson(json.value("badgeAnim").toObject());
    s.exitAnim.fromJson(json.value("exitAnim").toObject());
    if (json.contains("rows")) {
        s.rows.clear();
        for (const auto &value : json.value("rows").toArray()) {
            const QJsonObject r = value.toObject();
            Row row;
            row.icon = r.value("icon").toString();
            row.label = r.value("label").toString();
            row.value = qBound(0, r.value("value").toInt(50), 100);
            row.verdict = r.value("verdict").toInt(0);
            row.from = qBound(0, r.value("from").toInt(0), 100);
            row.color = QColor(r.value("color").toString());
            row.highlight = r.value("highlight").toBool();
            s.rows << row;
        }
    }
    return s;
}

QList<QPair<QString, QString>> themes()
{
    return {{"gray", tr("Flat gray")},
            {"gold", tr("Gold")},
            {"neon", tr("Neon")},
            {"ice", tr("Ice")},
            {"blood", tr("Blood red")},
            {"dark", tr("Dark")},
            {"toxic", tr("Toxic green")},
            {"royal", tr("Royal purple")}};
}

void applyTheme(Card &c, const QString &theme)
{
    const Card d = Card::defaults();
    // Start from the gray template, keep the layout and animations.
    c.panelColor = d.panelColor;
    c.borderColor = d.borderColor;
    c.titleBoxColor = d.titleBoxColor;
    c.iconBoxColor = d.iconBoxColor;
    c.barTrackColor = d.barTrackColor;
    c.barFillColor = d.barFillColor;
    c.panelEffect = d.panelEffect;
    c.titleStyle.color = c.labelStyle.color = c.valueStyle.color = Qt::white;
    c.titleStyle.effect = c.labelStyle.effect = c.valueStyle.effect = QStringLiteral("none");
    c.titleStyle.outlineWidth = c.labelStyle.outlineWidth = 0;
    c.upColor = d.upColor;
    c.downColor = d.downColor;
    if (theme == "gold") {
        c.panelColor = QColor("#2a2418");
        c.borderColor = QColor("#e8b74a");
        c.titleBoxColor = QColor("#c8902a");
        c.iconBoxColor = QColor("#c8902a");
        c.barFillColor = QColor("#f2c14e");
        c.panelEffect = QStringLiteral("gradient");
        c.titleStyle.effect = QStringLiteral("gradient");
        c.titleStyle.color = QColor("#fff3c4");
        c.titleStyle.effectColor = QColor("#e0952a");
        c.titleStyle.outlineWidth = 2;
        c.titleStyle.outline = QColor("#3a2600");
    } else if (theme == "neon") {
        c.panelColor = QColor("#120b2a");
        c.borderColor = QColor("#ff3df2");
        c.titleBoxColor = QColor("#1d1240");
        c.iconBoxColor = QColor("#1d1240");
        c.barTrackColor = QColor(10, 6, 24, 210);
        c.barFillColor = QColor("#26f0ff");
        c.panelEffect = QStringLiteral("shadow");
        c.titleStyle.effect = QStringLiteral("glow");
        c.titleStyle.effectColor = QColor("#ff3df2");
        c.labelStyle.effect = QStringLiteral("glow");
        c.labelStyle.effectColor = QColor("#26f0ff");
    } else if (theme == "ice") {
        c.panelColor = QColor("#cfe9f7");
        c.borderColor = QColor("#ffffff");
        c.titleBoxColor = QColor("#6fb6de");
        c.iconBoxColor = QColor("#6fb6de");
        c.barTrackColor = QColor(20, 50, 80, 170);
        c.barFillColor = QColor("#7fd8ff");
        c.panelEffect = QStringLiteral("glass");
        c.titleStyle.outlineWidth = 2;
        c.titleStyle.outline = QColor("#1d4f73");
        c.labelStyle.outlineWidth = 1.5;
        c.labelStyle.outline = QColor("#1d4f73");
    } else if (theme == "blood") {
        c.panelColor = QColor("#2a0b0e");
        c.borderColor = QColor("#ff4d5a");
        c.titleBoxColor = QColor("#8c1520");
        c.iconBoxColor = QColor("#8c1520");
        c.barFillColor = QColor("#e0283a");
        c.panelEffect = QStringLiteral("gradient");
        c.titleStyle.effect = QStringLiteral("shine");
        c.titleStyle.effectColor = QColor("#ff9aa2");
    } else if (theme == "dark") {
        c.panelColor = QColor("#15161a");
        c.borderColor = QColor("#3a3c44");
        c.titleBoxColor = QColor("#22242a");
        c.iconBoxColor = QColor("#22242a");
        c.barTrackColor = QColor(255, 255, 255, 18);
        c.barFillColor = QColor("#e8e8ee");
        c.panelEffect = QStringLiteral("shadow");
        c.labelStyle.color = QColor("#ffffff");
        c.labelStyle.outlineWidth = 1.5;
        c.labelStyle.outline = QColor("#000000");
    } else if (theme == "toxic") {
        c.panelColor = QColor("#101a0c");
        c.borderColor = QColor("#9dff3a");
        c.titleBoxColor = QColor("#24400f");
        c.iconBoxColor = QColor("#24400f");
        c.barFillColor = QColor("#7dff2e");
        c.panelEffect = QStringLiteral("shadow");
        c.titleStyle.effect = QStringLiteral("glow");
        c.titleStyle.effectColor = QColor("#7dff2e");
        c.labelStyle.outlineWidth = 1.5;
        c.labelStyle.outline = QColor("#0b1a05");
    } else if (theme == "royal") {
        c.panelColor = QColor("#24133d");
        c.borderColor = QColor("#e7c86e");
        c.titleBoxColor = QColor("#4a2a7a");
        c.iconBoxColor = QColor("#4a2a7a");
        c.barFillColor = QColor("#b07cff");
        c.panelEffect = QStringLiteral("gradient");
        c.titleStyle.effect = QStringLiteral("gradient");
        c.titleStyle.color = QColor("#fff1c2");
        c.titleStyle.effectColor = QColor("#e7c86e");
    }
}

QJsonObject styleJson(const Card &card)
{
    QJsonObject json = card.toJson();
    for (const char *key : {"title", "headerIcon", "rows", "durationSeconds", "panelFill"})
        json.remove(key);
    return json;
}

void applyStyle(Card &card, const QJsonObject &style)
{
    QJsonObject json = card.toJson();
    for (auto it = style.constBegin(); it != style.constEnd(); ++it)
        json[it.key()] = it.value();
    const Card styled = Card::fromJson(json);
    card = styled;
}

bool needsFullLength(const Card &settings)
{
    return isAnimatedAfterFill(settings) || settings.exitAnim.type != "none";
}

QStringList barEffects()
{
    return {"liquid", "glow", "solid", "gradient", "stripes", "shine"};
}

QString barEffectName(const QString &effect)
{
    if (effect == "gradient")
        return tr("Gradient");
    if (effect == "glow")
        return tr("Glow");
    if (effect == "stripes")
        return tr("Moving stripes");
    if (effect == "shine")
        return tr("Shine sweep");
    if (effect == "liquid")
        return tr("Liquid (water)");
    return tr("Solid");
}

QList<QPair<QString, QString>> animationTypes()
{
    return {{"none", tr("None")},
            {"fade", tr("Fade in")},
            {"slideLeft", tr("Slide in from left")},
            {"slideRight", tr("Slide in from right")},
            {"slideUp", tr("Slide up")},
            {"slideDown", tr("Slide down")},
            {"pop", tr("Pop")},
            {"zoom", tr("Zoom in")},
            {"flip", tr("Flip")},
            {"typewriter", tr("Typewriter (text)")}};
}

QList<QPair<QString, QString>> textEffects()
{
    return {{"none", tr("None")},
            {"glow", tr("Glow")},
            {"gradient", tr("Gradient")},
            {"shine", tr("Shine sweep")}};
}

QList<QPair<QString, QString>> iconEffects()
{
    return {{"none", tr("None")},
            {"glow", tr("Glow")},
            {"shadow", tr("Shadow")},
            {"pulse", tr("Pulse")},
            {"float", tr("Float")}};
}

QList<QPair<QString, QString>> iconShapes()
{
    return {{"rounded", tr("Rounded square")},
            {"square", tr("Square")},
            {"circle", tr("Circle")},
            {"none", tr("No box")}};
}

QList<QPair<QString, QString>> badgeEffects()
{
    return {{"none", tr("None")},
            {"glow", tr("Glow")},
            {"pulse", tr("Pulse")},
            {"bounce", tr("Bounce")}};
}

QList<QPair<QString, QString>> panelEffects()
{
    return {{"none", tr("Flat")},
            {"shadow", tr("Drop shadow")},
            {"gradient", tr("Gradient")},
            {"glass", tr("Glass")}};
}

static double easeOutCubic(double t)
{
    t = qBound(0.0, t, 1.0);
    return 1.0 - qPow(1.0 - t, 3.0);
}

static double easeOutBack(double t)
{
    t = qBound(0.0, t, 1.0);
    const double c1 = 1.70158;
    const double c3 = c1 + 1.0;
    return 1.0 + c3 * qPow(t - 1.0, 3.0) + c1 * qPow(t - 1.0, 2.0);
}

double fillProgress(const Card &s, double seconds)
{
    if (s.fillSeconds <= 0.0)
        return 1.0;
    const double t = seconds / s.fillSeconds;
    if (t <= 0.0)
        return 0.0;
    if (!s.bounce && s.barEffect != "liquid")
        return easeOutCubic(t);
    // An underdamped spring: past the value by about a tenth, then settles.
    const double zeta = 0.5;
    const double omega = 9.0;
    const double wd = omega * qSqrt(1.0 - zeta * zeta);
    const double decay = qExp(-zeta * omega * t);
    return 1.0 - decay * (qCos(wd * t) + zeta * omega / wd * qSin(wd * t));
}

// When each part starts, in seconds from the start of the clip.
static double contentStart(const Card &s)
{
    return s.panelAnim.type == "none" ? 0.0 : s.panelAnim.delay + s.panelAnim.duration * 0.6;
}

static double rowStart(const Card &s, int row)
{
    return contentStart(s) + 0.15 + row * s.staggerSeconds;
}

static double animEnd(const Animation &a)
{
    return a.type == "none" ? 0.0 : a.delay + a.duration;
}

double animationSeconds(const Card &s)
{
    const int n = qMax(1, int(s.rows.size()));
    const double settle = (s.bounce || s.barEffect == "liquid") ? 0.45 : 0.0;
    const double lastRow = rowStart(s, n - 1);
    double end = lastRow + s.fillSeconds * (1.0 + settle);
    end = qMax(end, lastRow + s.fillSeconds * 0.85 + animEnd(s.badgeAnim));
    end = qMax(end, lastRow + animEnd(s.iconAnim));
    end = qMax(end, lastRow + animEnd(s.labelAnim));
    end = qMax(end, contentStart(s) + animEnd(s.titleAnim));
    end = qMax(end, animEnd(s.panelAnim));
    return end + 0.1;
}

double loopStartSeconds(const Card &s)
{
    // The entrance is over and the bars have settled.
    return animationSeconds(s) + 1.0;
}

double loopSeconds(const Card &s)
{
    return isAnimatedAfterFill(s) ? kLoopSeconds : 0.0;
}

bool isAnimatedAfterFill(const Card &s)
{
    return s.barEffect == "stripes" || s.barEffect == "shine" || s.barEffect == "liquid"
           || s.iconEffect == "pulse" || s.iconEffect == "float" || s.badgeEffect == "pulse"
           || s.badgeEffect == "bounce" || s.titleStyle.effect == "shine"
           || s.labelStyle.effect == "shine" || s.valueStyle.effect == "shine"
           || std::any_of(s.rows.cbegin(), s.rows.cend(), [](const Row &r) { return r.highlight; });
}

// ---- Layout -----------------------------------------------------------

struct Layout
{
    double k{1};
    QRectF panel;
    double width{kWidth};
    double pad{kPad};
    double headerH{kHeaderH};
    double iconS{kIconSize};
    double barH{kBarH};
    double badgeS{kBadgeSize};
    double rowH{kBarH + 16};
    double rowGap{kRowGap};
    double rowsTop{0};
    bool badges{true};
};

static Layout layoutFor(const Card &s, const QSize &frame)
{
    Layout l;
    l.width = kWidth * qBound(40.0, s.panelWidth, 250.0) / 100.0;
    l.pad = kPad * qBound(0.0, s.padding, 400.0) / 100.0;
    const bool header = !s.title.isEmpty() || !s.headerIcon.isEmpty();
    l.headerH = header ? kHeaderH * qBound(30.0, s.titleHeight, 300.0) / 100.0 : 0.0;
    l.iconS = kIconSize * qBound(0.0, s.iconSize, 300.0) / 100.0;
    l.barH = kBarH * qBound(20.0, s.barHeight, 300.0) / 100.0;
    l.badges = false;
    for (const auto &row : s.rows)
        l.badges = l.badges || row.verdict != NoVerdict;
    l.badgeS = l.badges ? kBadgeSize * qBound(20.0, s.badgeSize, 300.0) / 100.0 : 0.0;
    l.rowH = qMax(l.barH, qMax(l.iconS, l.badgeS)) + 8;
    l.rowGap = kRowGap * qBound(0.0, s.rowSpacing, 500.0) / 100.0;
    l.rowsTop = l.pad + (header ? l.headerH + kRowGap * 1.2 : 0.0);
    const int n = s.rows.size();
    const double height = l.rowsTop + n * l.rowH + qMax(0, n - 1) * l.rowGap + l.pad;
    // Keep the card inside the frame however large it is set.
    const double k = frame.height() / 1080.0 * qBound(0.2, s.scale, 3.0);
    const double fit = qMin(frame.width() * 0.96 / l.width, frame.height() * 0.96 / height);
    l.k = qMin(k, fit);
    const double w = l.width * l.k;
    const double h = height * l.k;
    const double margin = frame.height() * 0.06;
    double x = (frame.width() - w) / 2.0;
    if (s.position == "left")
        x = margin;
    else if (s.position == "right")
        x = frame.width() - w - margin;
    l.panel = QRectF(x, (frame.height() - h) / 2.0, w, h);
    return l;
}

QRectF panelRect(const Card &s, const QSize &frame)
{
    return layoutFor(s, frame).panel;
}

// ---- Animation --------------------------------------------------------

struct Look
{
    double opacity{1.0};
    QPointF offset;
    double scale{1.0};
    double scaleX{1.0};
    double chars{1.0}; ///< share of the text shown (typewriter)
};

static Look lookAt(const Animation &a, double t, double k)
{
    Look look;
    if (a.type == "none")
        return look;
    t -= a.delay;
    const double u = a.duration > 0.0 ? qBound(0.0, t / a.duration, 1.0) : (t >= 0 ? 1.0 : 0.0);
    const double e = easeOutCubic(u);
    if (a.type == "slideLeft" || a.type == "slideRight") {
        look.offset.setX((a.type == "slideLeft" ? -1 : 1) * (1.0 - e) * 140 * k);
        look.opacity = qMin(1.0, u * 2.5);
    } else if (a.type == "slideUp" || a.type == "slideDown") {
        look.offset.setY((a.type == "slideUp" ? 1 : -1) * (1.0 - e) * 70 * k);
        look.opacity = qMin(1.0, u * 2.5);
    } else if (a.type == "pop") {
        look.scale = easeOutBack(u);
        look.opacity = qMin(1.0, u * 3.0);
    } else if (a.type == "zoom") {
        look.scale = 1.0 + (1.0 - e) * 0.8;
        look.opacity = e;
    } else if (a.type == "flip") {
        look.scaleX = qMax(0.0, easeOutBack(u));
        look.opacity = u > 0 ? 1.0 : 0.0;
    } else if (a.type == "typewriter") {
        look.chars = u;
        look.opacity = u > 0 ? 1.0 : 0.0;
    } else { // fade
        look.opacity = e;
    }
    return look;
}

// Applies a look around a center; returns false if nothing would show.
static bool applyLook(QPainter &p, const Look &look, const QPointF &center)
{
    if (look.opacity <= 0.002 || look.scale <= 0.002 || look.scaleX <= 0.002)
        return false;
    p.setOpacity(p.opacity() * look.opacity);
    p.translate(center + look.offset);
    p.scale(look.scale * look.scaleX, look.scale);
    p.translate(-center);
    return true;
}

// ---- Text -------------------------------------------------------------

static void drawText(QPainter &p, const QRectF &rect, const TextStyle &style, const QString &text,
                     double defaultPx, double k, double seconds, double chars = 1.0)
{
    const QString full = style.upper ? text.toUpper() : text;
    if (full.isEmpty())
        return;
    QFont font(QStringList{style.font, "Bahnschrift", "Segoe UI", "Arial"});
    font.setPixelSize(qMax(4, int(defaultPx * k * qBound(20.0, style.size, 400.0) / 100.0)));
    font.setWeight(QFont::Weight(qBound(100, style.weight, 900)));
    font.setItalic(style.italic);
    if (style.spacing != 0.0)
        font.setLetterSpacing(QFont::PercentageSpacing, 100.0 + style.spacing);
    // Too wide for its place: shrink to fit.
    const double room = rect.width() - 12 * k;
    double wide = QFontMetricsF(font).horizontalAdvance(full);
    if (wide > room && room > 0) {
        font.setPixelSize(qMax(4, int(font.pixelSize() * room / wide)));
        wide = QFontMetricsF(font).horizontalAdvance(full);
    }
    const QFontMetricsF metrics(font);
    double x = rect.center().x() - wide / 2.0;
    if (style.align == "left")
        x = rect.left() + 8 * k;
    else if (style.align == "right")
        x = rect.right() - 8 * k - wide;
    const double baseline = rect.center().y() + (metrics.ascent() - metrics.descent()) / 2.0;
    const QString shown = chars >= 1.0 ? full : full.left(qCeil(full.size() * chars));
    if (shown.isEmpty())
        return;
    QPainterPath path;
    path.addText(QPointF(x, baseline), font, shown);

    p.save();
    p.setPen(Qt::NoPen);
    if (style.effect == "glow") {
        for (int i = 3; i >= 1; --i) {
            QColor glow = style.effectColor;
            glow.setAlpha(45);
            QPen pen(glow, (style.outlineWidth * 2 + i * 5) * k);
            pen.setJoinStyle(Qt::RoundJoin);
            p.strokePath(path, pen);
        }
    }
    if (style.shadow)
        p.fillPath(path.translated(1.6 * k, 2.2 * k), QColor(0, 0, 0, 150));
    if (style.outlineWidth > 0.0) {
        QPen pen(style.outline, style.outlineWidth * 2 * k);
        pen.setJoinStyle(Qt::RoundJoin);
        p.strokePath(path, pen);
    }
    if (style.effect == "gradient") {
        const QRectF box = path.boundingRect();
        QLinearGradient g(box.topLeft(), box.bottomLeft());
        g.setColorAt(0, style.color);
        g.setColorAt(1, style.effectColor);
        p.fillPath(path, g);
    } else {
        p.fillPath(path, style.color);
    }
    if (style.effect == "shine") {
        // A light band across the text every 2.5 seconds.
        const QRectF box = path.boundingRect();
        const double cycle = std::fmod(qMax(0.0, seconds), 2.5) / 2.5;
        const double sx = box.left() - 40 * k + cycle * (box.width() + 80 * k);
        QLinearGradient shine(QPointF(sx - 30 * k, 0), QPointF(sx + 30 * k, 0));
        shine.setColorAt(0, QColor(255, 255, 255, 0));
        QColor light = style.effectColor.lighter(160);
        light.setAlpha(220);
        shine.setColorAt(0.5, light);
        shine.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillPath(path, shine);
    }
    p.restore();
}

// ---- Icons ------------------------------------------------------------

static bool isImagePath(const QString &icon)
{
    return (icon.contains('/') || icon.contains('\\')) && QFileInfo::exists(icon);
}

static QImage loadIcon(const QString &path)
{
    // Rendering a card draws the same icons on every frame, from several
    // threads at once.
    static QHash<QString, QImage> cache;
    static QMutex mutex;
    QMutexLocker locker(&mutex);
    const QString key = path + QFileInfo(path).lastModified().toString(Qt::ISODate);
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();
    QImage image(path);
    if (cache.size() > 64)
        cache.clear();
    cache.insert(key, image);
    return image;
}

static void drawIcon(QPainter &p, const QString &icon, const QRectF &box, const QColor &textColor)
{
    if (icon.isEmpty())
        return;
    const QRectF inner = box.adjusted(box.width() * 0.12,
                                      box.height() * 0.12,
                                      -box.width() * 0.12,
                                      -box.height() * 0.12);
    if (isImagePath(icon)) {
        const QImage image = loadIcon(icon);
        if (!image.isNull()) {
            QSizeF size = image.size();
            size.scale(inner.size(), Qt::KeepAspectRatio);
            const QRectF target(inner.center().x() - size.width() / 2,
                                inner.center().y() - size.height() / 2,
                                size.width(),
                                size.height());
            p.drawImage(target, image);
        }
        return;
    }
    QFont font(QStringList{"Segoe UI Emoji", "Apple Color Emoji", "Noto Color Emoji", "Segoe UI"});
    font.setPixelSize(qMax(4, int(inner.height() * 0.82)));
    p.setFont(font);
    p.setPen(textColor);
    p.drawText(box, Qt::AlignCenter, icon);
}

static void drawChevron(QPainter &p, const QPointF &center, double w, double h, bool up)
{
    const double dir = up ? -1.0 : 1.0;
    QPainterPath path;
    path.moveTo(center.x() - w / 2, center.y() - dir * h / 2);
    path.lineTo(center.x(), center.y() + dir * h / 2);
    path.lineTo(center.x() + w / 2, center.y() - dir * h / 2);
    p.drawPath(path);
}

// ---- Bars -------------------------------------------------------------

// Water in a sideways bar: the leading edge is a moving wave, a lighter wave
// sloshes behind it, and a few bubbles drift up.
static void drawLiquid(QPainter &p, const QRectF &inner, double fill, double velocity,
                       double seconds, int seed, const QColor &c, double k)
{
    const double edge = inner.left() + inner.width() * fill;
    const double h = inner.height();
    // Waves grow while the bar moves and calm down to a gentle ripple.
    const double amp = h * (0.07 + qMin(0.22, qAbs(velocity) * 0.12));
    // Every motion here repeats within kLoopSeconds (frequencies are steps of
    // 1 / kLoopSeconds), so the clip can loop it without a jump.
    const double phase = 2 * M_PI * 1.2 * seconds + seed * 1.3;
    const double phase2 = 2 * M_PI * 1.6 * seconds + seed * 1.7;
    auto wave = [&](double offset, double phaseShift, double scale) {
        QPainterPath path;
        path.moveTo(inner.left() - 2 * k, inner.top() - 2 * k);
        const int steps = 16;
        for (int i = 0; i <= steps; ++i) {
            const double yr = double(i) / steps;
            const double x = edge + offset
                             + scale * amp
                                   * (qSin(2 * M_PI * yr * 1.1 + phase + phaseShift)
                                      + 0.45 * qSin(2 * M_PI * yr * 2.3 - phase2 - 1.3 * phaseShift));
            path.lineTo(qMax(inner.left(), x), inner.top() + yr * h);
        }
        path.lineTo(inner.left() - 2 * k, inner.bottom() + 2 * k);
        path.closeSubpath();
        return path;
    };
    // The lighter wave behind, a little ahead of the water.
    QColor back = c.lighter(135);
    back.setAlpha(110);
    p.setBrush(back);
    p.drawPath(wave(amp * 0.6, 1.9, 0.8));
    // The water: lighter at the top, deeper below.
    const QPainterPath front = wave(0.0, 0.0, 1.0);
    QLinearGradient body(inner.topLeft(), inner.bottomLeft());
    body.setColorAt(0, c.lighter(125));
    body.setColorAt(0.55, c);
    body.setColorAt(1, c.darker(150));
    p.setBrush(body);
    p.drawPath(front);
    // Bubbles rise inside the water.
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 110), 1.2 * k));
    for (int b = 0; b < 7; ++b) {
        const double r1 = std::fmod((seed * 7 + b) * 0.6180339, 1.0);
        const double r2 = std::fmod((seed * 13 + b) * 0.7548776, 1.0);
        const double x = inner.left() + (edge - inner.left() - amp * 2) * r1;
        if (x < inner.left() + 3 * k)
            continue;
        const double speed = qRound((0.5 + r2) * 5.0) / 5.0; // steps of 0.2 a second
        const double rise = std::fmod(seconds * speed + r2, 1.0);
        const double y = inner.bottom() - rise * h;
        const double radius = h * (0.04 + 0.05 * r2);
        p.drawEllipse(QPointF(x + qSin(2 * M_PI * 0.8 * seconds + b) * 2 * k, y), radius, radius);
    }
    // A bright line on the surface.
    p.setPen(QPen(QColor(255, 255, 255, 120), 1.5 * k));
    QPainterPath surface;
    const int steps = 16;
    for (int i = 0; i <= steps; ++i) {
        const double yr = double(i) / steps;
        const double x = edge
                         + amp
                               * (qSin(2 * M_PI * yr * 1.1 + phase)
                                  + 0.45 * qSin(2 * M_PI * yr * 2.3 - 1.3 * phase));
        const QPointF point(qMax(inner.left(), x), inner.top() + yr * h);
        if (i == 0)
            surface.moveTo(point);
        else
            surface.lineTo(point);
    }
    p.drawPath(surface);
    p.setPen(Qt::NoPen);
}

static void drawBar(QPainter &p, const Card &s, const QRectF &bar, const QColor &c, double fill,
                    double velocity, bool moving, double seconds, int seed, double k)
{
    const double radius = s.barRadius * k;
    p.setPen(s.barBorder > 0 ? QPen(s.borderColor, s.barBorder * k) : Qt::NoPen);
    p.setBrush(s.barTrackColor);
    p.drawRoundedRect(bar, radius, radius);
    const QRectF inner = bar.adjusted(2 * k, 2 * k, -2 * k, -2 * k);
    if (fill > 0.002) {
        const QRectF filled(inner.left(), inner.top(), inner.width() * fill, inner.height());
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(inner, radius * 0.6, radius * 0.6);
        if (s.barEffect == "glow" || s.barEffect == "liquid") {
            // A soft halo around the filled part, outside the clip.
            for (int i = 4; i >= 1; --i) {
                QColor halo = c;
                halo.setAlpha((s.barEffect == "liquid" ? 10 : 18) * (5 - i));
                p.setPen(Qt::NoPen);
                p.setBrush(halo);
                p.drawRoundedRect(filled.adjusted(-i * 2 * k, -i * 2 * k, i * 2 * k, i * 2 * k),
                                  radius + i * 2 * k,
                                  radius + i * 2 * k);
            }
        }
        p.setClipPath(clip);
        p.setPen(Qt::NoPen);
        if (s.barEffect == "liquid") {
            drawLiquid(p, inner, fill, velocity, seconds, seed, c, k);
            p.restore();
        } else {
            if (s.barEffect == "solid" || s.barEffect == "stripes" || s.barEffect == "shine") {
                p.setBrush(c);
            } else {
                QLinearGradient g(filled.topLeft(), filled.topRight());
                g.setColorAt(0, c.darker(170));
                g.setColorAt(1, s.barEffect == "glow" ? c.lighter(115) : c);
                p.setBrush(g);
            }
            p.drawRect(filled);
            // A glossy top half on every style.
            QLinearGradient gloss(filled.topLeft(), filled.bottomLeft());
            gloss.setColorAt(0, QColor(255, 255, 255, 60));
            gloss.setColorAt(0.5, QColor(255, 255, 255, 10));
            gloss.setColorAt(0.51, QColor(0, 0, 0, 0));
            gloss.setColorAt(1, QColor(0, 0, 0, 40));
            p.setBrush(gloss);
            p.drawRect(filled);
            if (s.barEffect == "stripes") {
                p.setClipRect(filled, Qt::IntersectClip);
                const double gap = 22.0 * k;
                const double offset = std::fmod(seconds * 2.0 * gap, gap); // one gap every 0.5 s
                QPainterPath stripes;
                for (double x = filled.left() - filled.height() - gap + offset; x < filled.right();
                     x += gap) {
                    QPolygonF band;
                    band << QPointF(x, filled.bottom()) << QPointF(x + gap / 2, filled.bottom())
                         << QPointF(x + gap / 2 + filled.height(), filled.top())
                         << QPointF(x + filled.height(), filled.top());
                    stripes.addPolygon(band);
                }
                p.setBrush(QColor(255, 255, 255, 45));
                p.drawPath(stripes);
            } else if (s.barEffect == "shine") {
                // A light band that sweeps across the bar every 2.5 seconds.
                p.setClipRect(filled, Qt::IntersectClip);
                const double cycle = std::fmod(qMax(0.0, seconds), 2.5) / 2.5;
                const double x = filled.left() - 60 * k + cycle * (filled.width() + 120 * k);
                QLinearGradient shine(QPointF(x - 40 * k, 0), QPointF(x + 40 * k, 0));
                shine.setColorAt(0, QColor(255, 255, 255, 0));
                shine.setColorAt(0.5, QColor(255, 255, 255, 120));
                shine.setColorAt(1, QColor(255, 255, 255, 0));
                p.setBrush(shine);
                p.drawRect(filled);
            }
            if (s.barEffect == "glow" && moving) {
                // The leading edge glows while the bar moves.
                QLinearGradient edge(QPointF(filled.right() - 14 * k, 0),
                                     QPointF(filled.right(), 0));
                edge.setColorAt(0, QColor(255, 255, 255, 0));
                edge.setColorAt(1, QColor(255, 255, 255, 170));
                p.setBrush(edge);
                p.drawRect(filled);
            }
            p.restore();
        }
    }
    if (s.ticks) {
        p.save();
        QColor tick = s.borderColor;
        tick.setAlpha(170);
        p.setPen(QPen(tick, 1.5 * k));
        const int count = qBound(2, s.tickCount, 40);
        for (int i = 1; i < count; ++i) {
            const double x = inner.left() + inner.width() * i / count;
            p.drawLine(QPointF(x, inner.top()), QPointF(x, inner.top() + inner.height() * 0.16));
        }
        p.restore();
    }
}

// ---- Boxes, badges ------------------------------------------------------

static void drawBox(QPainter &p, const QRectF &box, const QString &shape, const QColor &fill,
                    const QColor &border, double borderWidth, double k)
{
    if (shape == "none")
        return;
    p.setPen(borderWidth > 0 ? QPen(border, borderWidth * k) : Qt::NoPen);
    p.setBrush(fill);
    if (shape == "circle")
        p.drawEllipse(box);
    else if (shape == "square")
        p.drawRect(box);
    else
        p.drawRoundedRect(box, 6 * k, 6 * k);
}

static void drawBadge(QPainter &p, const Card &s, int verdict, const QRectF &box, double k)
{
    if (verdict == NoVerdict)
        return;
    p.save();
    p.setBrush(Qt::NoBrush);
    if (verdict == 0) {
        // Neutral: a dark disc in a light ring.
        const double r = box.width() * 0.4;
        if (s.badgeEffect == "glow") {
            for (int i = 3; i >= 1; --i) {
                QColor halo = s.borderColor;
                halo.setAlpha(30);
                p.setPen(Qt::NoPen);
                p.setBrush(halo);
                p.drawEllipse(box.center(), r + i * 3 * k, r + i * 3 * k);
            }
        }
        p.setPen(QPen(s.borderColor, 3.0 * k));
        p.setBrush(QColor(20, 20, 22));
        p.drawEllipse(box.center(), r, r);
        p.restore();
        return;
    }
    const bool up = verdict > 0;
    const int count = qMin(3, qAbs(verdict));
    const QColor color = up ? s.upColor : s.downColor;
    const double w = box.width() * 0.72;
    const double h = box.height() * 0.2;
    const double step = box.height() * 0.24;
    const double first = box.center().y() - (count - 1) * step / 2.0;
    const double unit = box.width() / kBadgeSize; // thicker on bigger badges
    for (int pass = 0; pass < 3; ++pass) {
        QPen pen;
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        if (pass == 0) {
            if (s.badgeEffect != "glow")
                continue;
            pen.setColor(QColor(color.red(), color.green(), color.blue(), 70));
            pen.setWidthF(13.0 * unit); // glow
        } else if (pass == 1) {
            pen.setColor(QColor(10, 30, 14));
            pen.setWidthF(9.0 * unit);
        } else {
            pen.setColor(color);
            pen.setWidthF(5.0 * unit);
        }
        p.setPen(pen);
        for (int i = 0; i < count; ++i)
            drawChevron(p, QPointF(box.center().x(), first + i * step), w, h, up);
    }
    p.restore();
}

// ---- The card -----------------------------------------------------------

void paint(QPainter &p, const Card &card, const QSize &frame, double seconds)
{
    // After the entrance the card loops its idle motion (waves, pulses) for
    // as long as the clip lasts; the exit still follows the clip's real time.
    const double loopStart = loopStartSeconds(card);
    const double loop = loopSeconds(card);
    double motion = seconds;
    if (loop <= 0.0)
        motion = qMin(seconds, loopStart);
    else if (seconds > loopStart + loop)
        motion = loopStart + std::fmod(seconds - loopStart, loop);
    Card looped;
    if (motion != seconds) {
        looped = card;
        looped.durationSeconds = card.durationSeconds - seconds + motion;
    }
    const Card &s = motion != seconds ? looped : card;
    seconds = motion;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const Layout l = layoutFor(s, frame);
    const QRectF &panel = l.panel;
    const double k = l.k;
    auto unit = [&panel, k](double x, double y, double w, double h) {
        return QRectF(panel.left() + x * k, panel.top() + y * k, w * k, h * k);
    };

    // The whole card comes in with the panel animation, and leaves with the
    // exit animation played backwards at the end of the clip.
    if (!applyLook(p, lookAt(s.panelAnim, seconds, k), panel.center())) {
        p.restore();
        return;
    }
    if (s.exitAnim.type != "none") {
        Animation exit = s.exitAnim;
        exit.delay = 0.0;
        if (!applyLook(p, lookAt(exit, s.durationSeconds - s.exitAnim.delay - seconds, k),
                       panel.center())) {
            p.restore();
            return;
        }
    }

    // Panel
    const double radius = s.radius * k;
    if (s.panelFill) {
        if (s.panelEffect == "shadow") {
            for (int i = 6; i >= 1; --i) {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(0, 0, 0, 16));
                const QRectF shadow = panel.translated(0, 6 * k).adjusted(-i * 2 * k, -i * 2 * k,
                                                                          i * 2 * k, i * 2 * k);
                p.drawRoundedRect(shadow, radius + i * 2 * k, radius + i * 2 * k);
            }
        }
        p.setPen(Qt::NoPen);
        if (s.panelEffect == "gradient") {
            QLinearGradient g(panel.topLeft(), panel.bottomLeft());
            g.setColorAt(0, s.panelColor.lighter(125));
            g.setColorAt(1, s.panelColor.darker(130));
            p.setBrush(g);
        } else if (s.panelEffect == "glass") {
            QColor glass = s.panelColor;
            glass.setAlpha(qMin(glass.alpha(), 175));
            p.setBrush(glass);
        } else {
            p.setBrush(s.panelColor);
        }
        p.drawRoundedRect(panel, radius, radius);
        if (!s.panelImage.isEmpty() && isImagePath(s.panelImage)) {
            // The picture covers the panel, cropped to fill it.
            const QImage image = loadIcon(s.panelImage);
            if (!image.isNull()) {
                p.save();
                QPainterPath clip;
                clip.addRoundedRect(panel, radius, radius);
                p.setClipPath(clip);
                p.setOpacity(p.opacity() * qBound(0.0, s.panelImageOpacity / 100.0, 1.0));
                QSizeF size = image.size();
                size.scale(panel.size(), Qt::KeepAspectRatioByExpanding);
                p.drawImage(QRectF(panel.center().x() - size.width() / 2,
                                   panel.center().y() - size.height() / 2,
                                   size.width(),
                                   size.height()),
                            image);
                p.restore();
            }
        }
        if (s.panelEffect == "glass") {
            QLinearGradient gloss(panel.topLeft(), panel.bottomLeft());
            gloss.setColorAt(0, QColor(255, 255, 255, 70));
            gloss.setColorAt(0.35, QColor(255, 255, 255, 12));
            gloss.setColorAt(0.36, QColor(255, 255, 255, 0));
            p.setBrush(gloss);
            p.drawRoundedRect(panel, radius, radius);
        }
    }
    if (s.borderWidth > 0) {
        const double half = s.borderWidth * k / 2.0;
        p.setPen(QPen(s.borderColor, s.borderWidth * k));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(panel.adjusted(half, half, -half, -half), radius, radius);
    }

    // Header: optional icon box and the title
    const double start = contentStart(s);
    if (l.headerH > 0) {
        p.save();
        const Look look = lookAt(s.titleAnim, seconds - start, k);
        const QRectF header = unit(l.pad, l.pad, l.width - 2 * l.pad, l.headerH);
        if (applyLook(p, look, header.center())) {
            double titleX = l.pad;
            if (!s.headerIcon.isEmpty()) {
                const QRectF box = unit(l.pad, l.pad, l.headerH, l.headerH);
                drawBox(p, box, s.iconShape == "none" ? "rounded" : s.iconShape, s.iconBoxColor,
                        s.borderColor, 2.0, k);
                drawIcon(p, s.headerIcon, box, s.labelStyle.color);
                titleX += l.headerH + 14;
            }
            const QRectF titleRect = unit(titleX, l.pad, l.width - l.pad - titleX, l.headerH);
            if (s.titleBox)
                drawBox(p, titleRect, "rounded", s.titleBoxColor, s.borderColor, 2.0, k);
            drawText(p, titleRect, s.titleStyle, s.title, kTitlePx * l.headerH / kHeaderH, k,
                     seconds, look.chars);
        }
        p.restore();
    }

    // Rows
    const double iconX = l.pad;
    const double barX = l.pad + (l.iconS > 0 ? l.iconS + 18 : 0);
    const double badgeRoom = l.badges ? l.badgeS + 18 : 0;
    const double barW = qMax(40.0, l.width - barX - badgeRoom - l.pad);
    for (int i = 0; i < s.rows.size(); ++i) {
        const Row &row = s.rows.at(i);
        const double y = l.rowsTop + i * (l.rowH + l.rowGap);
        const double begin = rowStart(s, i);
        const double t = s.fillSeconds > 0 ? (seconds - begin) / s.fillSeconds : 1.0;
        const double progress = fillProgress(s, seconds - begin);
        const double change = (row.value - row.from) / 100.0;
        const double fill = qBound(0.0, row.from / 100.0 + change * progress, 1.0);
        // Bar widths per second, for waves that grow while the bar moves.
        const double velocity = (fillProgress(s, seconds - begin + 0.02) - progress) / 0.02
                                * change;

        // Icon
        if (l.iconS > 0) {
            QRectF iconBox = unit(iconX, y + (l.rowH - l.iconS) / 2, l.iconS, l.iconS);
            p.save();
            Look look = lookAt(s.iconAnim, seconds - begin, k);
            if (s.iconEffect == "pulse")
                look.scale *= 1.0 + 0.06 * qSin(2 * M_PI * 1.2 * seconds + i * 0.7);
            else if (s.iconEffect == "float")
                look.offset += QPointF(0, 3.5 * k * qSin(2 * M_PI * 0.6 * seconds + i * 0.9));
            if (applyLook(p, look, iconBox.center())) {
                if (s.iconEffect == "glow") {
                    for (int g = 3; g >= 1; --g) {
                        QColor halo = row.color.isValid() ? row.color : s.barFillColor;
                        halo.setAlpha(28);
                        p.setPen(Qt::NoPen);
                        p.setBrush(halo);
                        const QRectF r = iconBox.adjusted(-g * 3 * k, -g * 3 * k, g * 3 * k, g * 3 * k);
                        if (s.iconShape == "circle" || s.iconShape == "none")
                            p.drawEllipse(r);
                        else
                            p.drawRoundedRect(r, 8 * k, 8 * k);
                    }
                } else if (s.iconEffect == "shadow") {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, 90));
                    const QRectF r = iconBox.translated(3 * k, 4 * k);
                    if (s.iconShape == "circle")
                        p.drawEllipse(r);
                    else if (s.iconShape != "none")
                        p.drawRoundedRect(r, 6 * k, 6 * k);
                }
                drawBox(p, iconBox, s.iconShape, s.iconBoxColor, s.borderColor, 2.0, k);
                drawIcon(p, row.icon, iconBox, s.labelStyle.color);
            }
            p.restore();
        }

        // Bar, name and number
        const QRectF bar = unit(barX, y + (l.rowH - l.barH) / 2, barW, l.barH);
        const QColor color = row.color.isValid() ? row.color : s.barFillColor;
        // The key stat glows once its bar is full, after a short white flash.
        const double highlightT = row.highlight ? seconds - begin - s.fillSeconds * 0.9 : -1.0;
        if (highlightT > 0) {
            const double pulse = 0.5 + 0.5 * qSin(2 * M_PI * 1.2 * highlightT - M_PI / 2);
            const double radius = s.barRadius * k;
            p.save();
            p.setPen(Qt::NoPen);
            for (int g = 4; g >= 1; --g) {
                QColor halo = color.lighter(115);
                halo.setAlpha(qBound(0, int((30 + 40 * pulse) * qMin(1.0, highlightT * 4)), 255));
                p.setBrush(halo);
                const double grow = g * 4.0 * k;
                p.drawRoundedRect(bar.adjusted(-grow, -grow, grow, grow), radius + grow, radius + grow);
            }
            p.restore();
        }
        drawBar(p, s, bar, color, fill, velocity, t < 1.0, seconds, i, k);
        if (highlightT > 0 && highlightT < 0.6) {
            const double flash = qExp(-highlightT * 7.0) * (1.0 - highlightT / 0.6);
            p.save();
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, qBound(0, int(200 * flash), 255)));
            p.drawRoundedRect(bar, s.barRadius * k, s.barRadius * k);
            p.restore();
        }
        p.save();
        const Look labelLook = lookAt(s.labelAnim, seconds - begin, k);
        if (applyLook(p, labelLook, bar.center())) {
            QRectF labelRect = bar;
            const double px = kLabelPx * l.barH / kBarH;
            if (s.showValue) {
                const int characters = s.valuePrefix.size() + s.valueSuffix.size()
                                       + QString::number(s.valueMax).size()
                                       + (s.valueMax < 20 ? 2 : 0);
                const double valueW = px * (0.6 * characters + 0.4) * k * s.valueStyle.size / 100.0;
                labelRect.setRight(bar.right() - valueW);
                const QRectF valueRect(bar.right() - valueW - 4 * k, bar.top(), valueW, bar.height());
                const double value = qBound(0.0, row.from + (row.value - row.from) * progress, 100.0)
                                     * s.valueMax / 100.0;
                // Small scales (out of 10) show a decimal.
                const QString number = s.valueMax < 20 ? QString::number(value, 'f', 1)
                                                       : QString::number(qRound(value));
                drawText(p, valueRect, s.valueStyle, s.valuePrefix + number + s.valueSuffix, px,
                         k, seconds);
            }
            drawText(p, labelRect, s.labelStyle, row.label, px, k, seconds, labelLook.chars);
        }
        p.restore();

        // The badge comes in when its bar is (nearly) full.
        if (l.badges && row.verdict != NoVerdict) {
            const QRectF badge = unit(l.width - l.pad - l.badgeS, y + (l.rowH - l.badgeS) / 2,
                                      l.badgeS, l.badgeS);
            const double badgeT = seconds - begin - s.fillSeconds * 0.85;
            Animation anim = s.badgeAnim;
            Look look;
            if (anim.type == "none") {
                if (badgeT < 0)
                    continue;
            } else {
                look = lookAt(anim, badgeT, k);
            }
            if (s.badgeEffect == "pulse" && badgeT > 0)
                look.scale *= 1.0 + 0.08 * qSin(2 * M_PI * 1.2 * badgeT);
            else if (s.badgeEffect == "bounce" && badgeT > 0)
                look.offset += QPointF(0, -qAbs(qSin(M_PI * 1.4 * badgeT)) * 5 * k
                                              * (row.verdict > 0 ? 1 : -1));
            p.save();
            if (applyLook(p, look, badge.center()))
                drawBadge(p, s, row.verdict, badge, k);
            p.restore();
        }
    }
    p.restore();
}

QImage renderFrame(const Card &settings, const QSize &frame, double seconds)
{
    QImage image(frame, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    paint(p, settings, frame, seconds);
    p.end();
    return image;
}

QImage renderMask(const Card &settings, const QSize &frame)
{
    QImage image(frame, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const Layout l = layoutFor(settings, frame);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawRoundedRect(l.panel, settings.radius * l.k, settings.radius * l.k);
    p.end();
    return image;
}

} // namespace StatCard
