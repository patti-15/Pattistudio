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
#include <functional>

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
#include <QObject>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QSaveFile>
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

Score Card::scoreAt(qint64 us) const
{
    auto it = scores.upperBound(us);
    return it == scores.cbegin() ? Score(scoreA, scoreB) : (--it).value();
}

void Card::setScore(qint64 us, Score value)
{
    value.first = qBound(0, value.first, 999);
    value.second = qBound(0, value.second, 999);
    if (us == 0) {
        scoreA = value.first;
        scoreB = value.second;
    } else if (us > 0) {
        scores.insert(us, value);
    }
}

Card Card::defaultsFor(const QString &kind)
{
    Card s = defaults();
    s.kind = kind;
    if (kind == "scoreboard") {
        s.rows.clear();
        s.title.clear();
        s.headerIcon.clear();
        s.iconA = QStringLiteral(":wing:");
        s.iconB = QStringLiteral(":paw:");
        s.durationSeconds = 180;
        s.panelAnim = {};
        s.panelColor = QColor("#191a20");
        s.panelEffect = "gradient";
        s.borderColor = QColor("#07080b");
        s.borderWidth = 2;
        s.radius = 6;
        s.position = "right";
        s.upColor = QColor("#55db58");
        s.downColor = QColor("#36c853");
        s.valueStyle.align = "center";
        s.valueStyle.font = QStringLiteral("Bahnschrift SemiCondensed");
        s.valueStyle.outlineWidth = 3;
        s.valueStyle.weight = 700;
        s.valueStyle.effect = "gradient";
        s.valueStyle.effectColor = QColor("#d6dce7");
    } else if (kind == "versus") {
        s.title = QStringLiteral("BOW VS CROSSBOW");
        s.headerIcon = QString();
        s.sides = {QStringLiteral("Bow"), QStringLiteral("Crossbow")};
        s.sideIcons = {QStringLiteral("🏹"), QStringLiteral("🎯")};
        s.sideColors = {QColor("#f2b632"), QColor("#4fa3ff"), QColor("#b06cff")};
        s.showValue = true;
        s.rows = {{QStringLiteral("💥"), QStringLiteral("Damage"), 82, NoVerdict, 0, QColor(), false, 74, 50},
                  {QStringLiteral("⚡"), QStringLiteral("Attack Speed"), 70, NoVerdict, 0, QColor(), false, 85, 50},
                  {QStringLiteral("🎯"), QStringLiteral("Crit"), 76, NoVerdict, 0, QColor(), false, 68, 50},
                  {QStringLiteral("🆚"), QStringLiteral("PvP"), 88, NoVerdict, 0, QColor(), false, 79, 50}};
    } else if (kind == "verdict") {
        s.title = QStringLiteral("RANGER");
        s.headerIcon = QStringLiteral("🏹");
        s.tier = QStringLiteral("S");
        s.verdictText = QStringLiteral("WORTH IT!");
        s.subtitle = QStringLiteral("After the rebalance");
        s.rows.clear();
    } else if (kind == "match") {
        s.title = QStringLiteral("1V1 TOURNAMENT");
        s.headerIcon = QStringLiteral("🏆");
        s.roundLabel = QStringLiteral("PART 3 - SEMI FINAL");
        s.playerA = QStringLiteral("Empatti");
        s.playerB = QStringLiteral("Mael");
        s.teamA = QStringLiteral("Team Elf");
        s.teamB = QStringLiteral("Team MC");
        s.iconA = QStringLiteral("🏹");
        s.iconB = QStringLiteral("🌿");
        s.scoreA = 2;
        s.scoreB = 1;
        s.winner = 1;
        s.sideColors = {QColor("#4fa3ff"), QColor("#ff5a5a")};
        s.rows.clear();
    } else if (kind == "guest") {
        s.title = QStringLiteral("Trae");
        s.headerIcon = QStringLiteral("🏹");
        s.tag = QStringLiteral("WITH");
        s.subtitle = QStringLiteral("Ranger main");
        s.position = QStringLiteral("left");
        s.titleStyle.align = QStringLiteral("left");
        s.titleStyle.spacing = 2;
        s.panelAnim = {QStringLiteral("slideRight"), 0.0, 0.45};
        s.titleAnim = {QStringLiteral("typewriter"), 0.15, 0.5};
        s.exitAnim = {QStringLiteral("slideLeft"), 0.0, 0.4};
        s.rows.clear();
    }
    return s;
}

QList<QPair<QString, QString>> kinds()
{
    return {{"stats", tr("Stat card (bars)")},
            {"scoreboard", tr("Scoreboard")},
            {"versus", tr("Comparison (A vs B)")},
            {"verdict", tr("Verdict / tier")},
            {"match", tr("Tournament match")},
            {"guest", tr("Guest name strip")}};
}

QColor tierColor(const QString &tier)
{
    const QString t = tier.trimmed().left(1).toUpper();
    if (t == "S")
        return QColor("#ffb627");
    if (t == "A")
        return QColor("#4cd964");
    if (t == "B")
        return QColor("#4fa3ff");
    if (t == "C")
        return QColor("#b06cff");
    if (t == "D")
        return QColor("#9aa0a6");
    if (t == "F")
        return QColor("#ff4b4b");
    return QColor("#f2b632");
}

QJsonObject Card::toJson() const
{
    QJsonObject json;
    json["version"] = 2;
    json["kind"] = kind;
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
    json["showChange"] = showChange;
    json["hiddenValues"] = hiddenValues;
    json["panelShine"] = panelShine;
    json["accentColor"] = colorName(accentColor);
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
        if (kind == "versus") {
            r["valueB"] = row.valueB;
            r["valueC"] = row.valueC;
        }
        rowsJson.append(r);
    }
    json["rows"] = rowsJson;
    if (kind == "versus") {
        json["sides"] = QJsonArray::fromStringList(sides);
        json["sideIcons"] = QJsonArray::fromStringList(sideIcons);
        QJsonArray colors;
        for (const auto &color : sideColors)
            colors.append(colorName(color));
        json["sideColors"] = colors;
        json["showWinner"] = showWinner;
    }
    if (kind == "verdict") {
        json["tier"] = tier;
        json["verdictText"] = verdictText;
        json["verdictGood"] = verdictGood;
    }
    if (kind == "verdict" || kind == "guest")
        json["subtitle"] = subtitle;
    if (kind == "scoreboard") {
        QJsonArray events;
        for (auto it = scores.cbegin(); it != scores.cend(); ++it)
            events.append(QJsonArray{it.key(), it.value().first, it.value().second});
        json["scores"] = events;
        json["scoreMotion"] = scoreMotion;
        json["scoreSeconds"] = scoreSeconds;
        json["separator"] = separator;
        json["insetX"] = insetX;
        json["insetY"] = insetY;
        json["panelOpacity"] = panelOpacity;
        json["scoreFlash"] = scoreFlash;
    }
    if (kind == "match" || kind == "scoreboard") {
        json["playerA"] = playerA;
        json["playerB"] = playerB;
        json["teamA"] = teamA;
        json["teamB"] = teamB;
        json["iconA"] = iconA;
        json["iconB"] = iconB;
        json["scoreA"] = scoreA;
        json["scoreB"] = scoreB;
        json["roundLabel"] = roundLabel;
        json["winner"] = winner;
    }
    if (kind == "guest")
        json["tag"] = tag;
    return json;
}

Card Card::fromJson(const QJsonObject &json)
{
    Card s = defaultsFor(json.value("kind").toString(QStringLiteral("stats")));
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
    s.showChange = json.value("showChange").toBool(s.showChange);
    s.hiddenValues = json.value("hiddenValues").toBool(s.hiddenValues);
    s.panelShine = json.value("panelShine").toBool(s.panelShine);
    s.accentColor = readColor(json, "accentColor", s.accentColor);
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
            row.valueB = qBound(0, r.value("valueB").toInt(50), 100);
            row.valueC = qBound(0, r.value("valueC").toInt(50), 100);
            s.rows << row;
        }
    }
    auto strings = [&json](const char *key, const QStringList &fallback) {
        if (!json.contains(key))
            return fallback;
        QStringList list;
        for (const auto &v : json.value(key).toArray())
            list << v.toString();
        return list;
    };
    s.sides = strings("sides", s.sides);
    s.sideIcons = strings("sideIcons", s.sideIcons);
    if (json.contains("sideColors")) {
        s.sideColors.clear();
        for (const auto &v : json.value("sideColors").toArray())
            s.sideColors << QColor(v.toString());
    }
    s.showWinner = json.value("showWinner").toBool(s.showWinner);
    s.tier = json.value("tier").toString(s.tier);
    s.verdictText = json.value("verdictText").toString(s.verdictText);
    s.verdictGood = json.value("verdictGood").toBool(s.verdictGood);
    s.subtitle = json.value("subtitle").toString(s.subtitle);
    s.playerA = json.value("playerA").toString(s.playerA);
    s.playerB = json.value("playerB").toString(s.playerB);
    s.teamA = json.value("teamA").toString(s.teamA);
    s.teamB = json.value("teamB").toString(s.teamB);
    s.iconA = json.value("iconA").toString(s.iconA);
    s.iconB = json.value("iconB").toString(s.iconB);
    s.scoreA = json.value("scoreA").toInt(s.scoreA);
    s.scoreB = json.value("scoreB").toInt(s.scoreB);
    if (s.kind == "scoreboard") {
        s.setScore(0, {s.scoreA, s.scoreB});
        for (const auto &event : json.value("scores").toArray()) {
            const auto a = event.toArray();
            if (a.size() == 3 && a.at(0).toInteger() > 0)
                s.setScore(a.at(0).toInteger(), {a.at(1).toInt(), a.at(2).toInt()});
        }
        s.scoreMotion = json.value("scoreMotion").toString(s.scoreMotion);
        s.scoreSeconds = qBound(0.05, json.value("scoreSeconds").toDouble(s.scoreSeconds), 2.0);
        s.separator = json.value("separator").toString(s.separator).left(3);
        s.insetX = qBound(0.0, json.value("insetX").toDouble(s.insetX), 45.0);
        s.insetY = qBound(0.0, json.value("insetY").toDouble(s.insetY), 90.0);
        s.panelOpacity = qBound(0.0, json.value("panelOpacity").toDouble(s.panelOpacity), 100.0);
        s.scoreFlash = json.value("scoreFlash").toBool(true);
    }
    s.roundLabel = json.value("roundLabel").toString(s.roundLabel);
    s.winner = qBound(0, json.value("winner").toInt(s.winner), 2);
    s.tag = json.value("tag").toString(s.tag);
    return s;
}

QList<QPair<QString, QString>> themes()
{
    return {{"circuit", tr("Arena Pro")},
            {"clean", tr("Studio Clean")},
            {"cinema", tr("Cinema Gold")},
            {"pop", tr("Creator Pop")},
            {"gray", tr("Flat gray")},
            {"gold", tr("Gold")},
            {"neon", tr("Neon")},
            {"ice", tr("Ice")},
            {"blood", tr("Blood red")},
            {"dark", tr("Dark")},
            {"toxic", tr("Toxic green")},
            {"royal", tr("Royal purple")},
            // Patti'studio: Empatti channel looks (Empatti brief, section 1).
            {"empatti", tr("Empatti green")},
            {"deathknight", tr("Death Knight purple")},
            {"inferno", tr("Inferno")},
            {"aurora", tr("Aurora")},
            {"ember", tr("Ember")},
            {"prism", tr("Prism (How Good Is It)")},
            {"seeker", tr("Seeker (violet and silver)")}};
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
    if (c.kind == "stats" && ((c.panelEffect == "clean" && c.titleStyle.font == "Segoe UI")
        || (c.panelEffect == "cinema" && c.titleStyle.font == "Georgia")
        || (c.panelEffect == "pop" && c.titleStyle.font == "Arial Black")))
        c.titleStyle.font = d.titleStyle.font;
    c.panelEffect = d.panelEffect;
    c.titleStyle.color = c.labelStyle.color = c.valueStyle.color = Qt::white;
    c.titleStyle.effect = c.labelStyle.effect = c.valueStyle.effect = QStringLiteral("none");
    c.titleStyle.outlineWidth = c.labelStyle.outlineWidth = 0;
    // A value outline from an earlier theme (Ice, Aurora, Ember) must not
    // stay on the next one.
    const Card kindDefaults = Card::defaultsFor(c.kind);
    c.valueStyle.outlineWidth = kindDefaults.valueStyle.outlineWidth;
    c.valueStyle.outline = kindDefaults.valueStyle.outline;
    c.upColor = d.upColor;
    c.downColor = d.downColor;
    c.accentColor = QColor();
    // Patti'studio: two broadcast themes with contrasting team colors.
    // Patti'studio: ratings use the same four visual families as Head to Head.
    if (theme == "circuit" || theme == "clean" || theme == "cinema" || theme == "pop") {
        const bool pro = theme == "circuit", clean = theme == "clean", cinema = theme == "cinema";
        c.panelColor = QColor(pro ? "#091628" : clean ? "#10191e" : cinema ? "#160f0d" : "#231239");
        c.borderColor = QColor(pro ? "#297799" : clean ? "#34434a" : cinema ? "#bb9359" : "#ff94d6");
        c.accentColor = QColor(pro ? "#ff4167" : clean ? "#85e4cf" : cinema ? "#f7d795" : "#ffda47");
        c.upColor = QColor(pro ? "#46edff" : clean ? "#85e4cf" : cinema ? "#ffe197" : "#5af4ef");
        c.downColor = QColor(cinema ? "#ff906c" : "#ff6481");
        c.titleBoxColor = QColor(pro ? "#123755" : clean ? "#192429" : cinema ? "#28180e" : "#471b60");
        c.iconBoxColor = c.titleBoxColor;
        c.barTrackColor = c.panelColor.lighter(175);
        c.barFillColor = c.upColor;
        c.titleStyle.color = cinema ? c.accentColor : QColor("#f9fbff");
        if (c.kind == "stats") {
            c.titleStyle.font = pro ? "Bahnschrift" : clean ? "Segoe UI" : cinema ? "Georgia" : "Arial Black";
        }
        c.valueStyle.color = c.upColor;
        c.labelStyle.color = QColor(cinema ? "#ffedda" : "#f1f6ff");
        c.panelEffect = c.kind == "scoreboard" ? (clean ? "none" : cinema ? "gradient" : "arena") : theme;
        if (c.kind == "stats") {
            c.barEffect = pro ? "stripes" : clean ? "solid" : cinema ? "gradient" : "segments";
            c.ticks = false;
        }
        if (pro || cinema) {
            c.titleStyle.effect = "shine";
            c.titleStyle.effectColor = pro ? c.upColor : QColor("#fffcda");
        } else if (!clean) {
            c.titleStyle.effect = "gradient";
            c.titleStyle.effectColor = c.accentColor;
        }
    } else if (theme == "prism") {
        c.panelColor = QColor("#0a1022");
        c.borderColor = QColor("#7383bb");
        c.accentColor = QColor("#9472ff");
        c.upColor = QColor("#50efc1");
        c.downColor = QColor("#ff547f");
        c.barFillColor = QColor("#49ddfa");
        c.barTrackColor = QColor("#1c2640");
        c.titleBoxColor = QColor("#241d48");
        c.iconBoxColor = QColor("#192442");
        c.panelEffect = c.kind == "scoreboard" ? "arena" : "prism";
        c.titleStyle.color = QColor("#f6f9ff");
        c.titleStyle.effect = "shine";
        c.titleStyle.effectColor = QColor("#99dcff");
        c.labelStyle.color = QColor("#dce8ff");
        c.valueStyle.color = QColor("#ffffff");
        c.valueStyle.effect = "gradient";
        c.valueStyle.effectColor = QColor("#8eeaff");
        if (c.kind == "stats") {
            c.barEffect = "segments";
            c.ticks = false;
        }
    } else if (theme == "aurora" || theme == "ember") {
        const bool cool = theme == "aurora";
        c.panelColor = QColor(cool ? "#10223b" : "#321625");
        c.borderColor = QColor(cool ? "#58dbec" : "#ffb05a");
        c.upColor = QColor(cool ? "#00dfc4" : "#ff9738");
        c.downColor = QColor(cool ? "#aa70ff" : "#ff3864");
        c.barFillColor = c.upColor;
        c.barTrackColor = c.panelColor.darker(175);
        c.iconBoxColor = c.titleBoxColor = c.panelColor.lighter(135);
        c.panelEffect = c.kind == "scoreboard" ? "arena" : "glass";
        c.titleStyle.effect = "shine";
        c.titleStyle.effectColor = c.borderColor;
        c.valueStyle.effect = "gradient";
        c.valueStyle.effectColor = QColor(cool ? "#9eeaff" : "#ffcf89");
        c.valueStyle.outline = QColor("#050b16");
        c.valueStyle.outlineWidth = 2;
        if (c.kind == "scoreboard") {
            c.scoreMotion = cool ? "roll" : "pop";
            c.scoreSeconds = cool ? 0.42 : 0.32;
            c.scoreFlash = true;
        }
    } else if (theme == "gold") {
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
        // White text on the pale glass needs a firm navy edge to read
        // over bright footage (1.5 px labels and unoutlined values washed out).
        c.labelStyle.outlineWidth = 2.5;
        c.labelStyle.outline = QColor("#123a5a");
        c.valueStyle.outlineWidth = 2.5;
        c.valueStyle.outline = QColor("#123a5a");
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
    } else if (theme == "empatti") {
        c.panelColor = QColor("#07140c");
        c.borderColor = QColor("#39ff14");
        c.titleBoxColor = QColor("#0e2a14");
        c.iconBoxColor = QColor("#0e2a14");
        c.barTrackColor = QColor(4, 20, 8, 220);
        c.barFillColor = QColor("#39ff14");
        c.panelEffect = QStringLiteral("shadow");
        c.titleStyle.effect = QStringLiteral("glow");
        c.titleStyle.effectColor = QColor("#39ff14");
        c.titleStyle.outlineWidth = 2;
        c.titleStyle.outline = QColor("#000000");
        c.labelStyle.outlineWidth = 1.5;
        c.labelStyle.outline = QColor("#000000");
        c.upColor = QColor("#00ff66");
        c.downColor = QColor("#ff1838");
    } else if (theme == "deathknight") {
        c.panelColor = QColor("#12061e");
        c.borderColor = QColor("#c400ff");
        c.titleBoxColor = QColor("#2a0a44");
        c.iconBoxColor = QColor("#2a0a44");
        c.barTrackColor = QColor(10, 2, 18, 220);
        c.barFillColor = QColor("#c400ff");
        c.panelEffect = QStringLiteral("gradient");
        c.titleStyle.effect = QStringLiteral("glow");
        c.titleStyle.effectColor = QColor("#c400ff");
        c.labelStyle.effect = QStringLiteral("glow");
        c.labelStyle.effectColor = QColor("#7a00b0");
    } else if (theme == "seeker") {
        // Patti'studio: the "How Good Is It? - Seeker" palette. A dark panel
        // with a thin metal edge and violet light, silver text, gold numbers,
        // ten separate cells per bar, and buff green / nerf red changes.
        c.panelColor = QColor("#0b0913");
        c.borderColor = QColor("#e5e7eb");
        c.accentColor = QColor("#a855f7");
        c.titleBoxColor = QColor("#1a0f2e");
        c.iconBoxColor = QColor("#170d29");
        c.barTrackColor = QColor(5, 5, 8, 235);
        c.barFillColor = QColor("#a855f7");
        c.panelEffect = c.kind == "scoreboard" ? QStringLiteral("arena") : QStringLiteral("metal");
        if (c.kind == "stats") {
            c.barEffect = QStringLiteral("segments");
            c.ticks = false;
        }
        c.titleStyle.color = QColor("#e5e7eb");
        c.titleStyle.effect = QStringLiteral("shine");
        c.titleStyle.effectColor = QColor("#a855f7");
        c.titleStyle.outlineWidth = 2;
        c.titleStyle.outline = QColor("#050508");
        c.labelStyle.color = QColor("#e5e7eb");
        c.labelStyle.outlineWidth = 1.5;
        c.labelStyle.outline = QColor("#050508");
        c.valueStyle.color = QColor("#ffd166");
        c.valueStyle.outlineWidth = 2;
        c.valueStyle.outline = QColor("#050508");
        c.upColor = QColor("#39ff14");
        c.downColor = QColor("#ff1838");
    } else if (theme == "inferno") {
        c.panelColor = QColor("#1c0802");
        c.borderColor = QColor("#ff6600");
        c.titleBoxColor = QColor("#7a1e00");
        c.iconBoxColor = QColor("#7a1e00");
        c.barFillColor = QColor("#ff8a00");
        c.panelEffect = QStringLiteral("gradient");
        c.titleStyle.effect = QStringLiteral("gradient");
        c.titleStyle.color = QColor("#fff0b0");
        c.titleStyle.effectColor = QColor("#ff4a00");
        c.titleStyle.outlineWidth = 2;
        c.titleStyle.outline = QColor("#2a0800");
    }
}

QJsonObject styleJson(const Card &card)
{
    QJsonObject json = card.toJson();
    for (const char *key :
         {"kind", "title", "headerIcon", "rows", "durationSeconds", "panelFill", "sides",
          "sideIcons", "tier", "verdictText", "verdictGood", "subtitle", "playerA", "playerB",
          "teamA", "teamB", "iconA", "iconB", "scoreA", "scoreB", "scores", "roundLabel", "winner", "tag"})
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
    return {"liquid", "glow", "solid", "gradient", "stripes", "shine", "segments"};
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
    if (effect == "segments")
        return tr("Segments (cells)");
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
            {"glass", tr("Glass")},
            {"arena", tr("Arena")},
            {"circuit", tr("Arena Pro")},
            {"clean", tr("Studio Clean")},
            {"cinema", tr("Cinema Gold")},
            {"pop", tr("Creator Pop")},
            {"prism", tr("Prism")},
            {"metal", tr("Metal edge")}};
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

// The panel's light pass, once the last bar is full.
static constexpr double kPanelShineSeconds = 0.9;
static double panelShineStart(const Card &s)
{
    return rowStart(s, qMax(0, int(s.rows.size()) - 1)) + s.fillSeconds + 0.25;
}

// Before/After: how long a loss shows red before its bar retracts.
static constexpr double kLossHoldSeconds = 0.25;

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
    if (s.kind == "verdict")
        end = qMax(end, rowStart(s, 0) + 0.1 + qMax(0.45, animEnd(s.badgeAnim)) + 0.9);
    else if (s.kind == "match")
        end = qMax(end, rowStart(s, 0) + 0.3 + s.fillSeconds * (1.0 + settle) + 0.4);
    else if (s.kind == "versus")
        end = qMax(end, lastRow + s.fillSeconds + 0.15 + qMax(0.3, animEnd(s.badgeAnim)));
    else if (s.kind == "guest")
        end = qMax(end, contentStart(s) + animEnd(s.titleAnim));
    if (s.kind == "stats" && s.showChange)
        end += kLossHoldSeconds;
    if (s.kind == "stats" && s.panelShine)
        end = qMax(end, panelShineStart(s) + kPanelShineSeconds);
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
    if (s.kind == "verdict")
        return !s.tier.isEmpty() || s.titleStyle.effect == "shine";
    if (s.kind == "match")
        return s.winner != 0 || s.iconEffect == "pulse";
    if (s.kind == "guest")
        return s.titleStyle.effect == "shine" || s.labelStyle.effect == "shine";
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
    double sidesH{0};  ///< comparison: the row of side names
    double winnerH{0}; ///< comparison: the winner line
};

static Layout layoutFor(const Card &s, const QSize &frame)
{
    Layout l;
    if (s.kind == "scoreboard") {
        l.width = 432 * qBound(0.85, s.panelWidth / 100, 1.8);
        const double w = frame.width(), h = frame.height();
        l.k = qMin(qMin(w, h) / 1080 * qBound(0.2, s.scale, 3.0), w / l.width);
        const double width = l.width * l.k, height = 108 * l.k;
        const double dx = qMin(w - width, w * s.insetX / 100);
        const double x = s.position == "left" ? dx
                         : s.position == "center" ? (w - width) / 2 : w - width - dx;
        l.panel = QRectF(x, qMax(0.0, h - height - h * s.insetY / 100), width, height);
        return l;
    }
    l.width = kWidth * qBound(40.0, s.panelWidth, 250.0) / 100.0;
    l.pad = kPad * qBound(0.0, s.padding, 400.0) / 100.0;
    const bool guest = s.kind == "guest";
    const bool header = !guest && (!s.title.isEmpty() || !s.headerIcon.isEmpty());
    l.headerH = header ? kHeaderH * qBound(30.0, s.titleHeight, 300.0) / 100.0 : 0.0;
    l.iconS = kIconSize * qBound(0.0, s.iconSize, 300.0) / 100.0;
    l.barH = kBarH * qBound(20.0, s.barHeight, 300.0) / 100.0;
    l.badges = false;
    for (const auto &row : s.rows)
        l.badges = l.badges || row.verdict != NoVerdict;
    if (s.hiddenValues)
        l.badges = false;
    l.badgeS = l.badges ? kBadgeSize * qBound(20.0, s.badgeSize, 300.0) / 100.0 : 0.0;
    l.rowH = qMax(l.barH, qMax(l.iconS, l.badgeS)) + 8;
    l.rowGap = kRowGap * qBound(0.0, s.rowSpacing, 500.0) / 100.0;
    l.rowsTop = l.pad + (header ? l.headerH + kRowGap * 1.2 : 0.0);
    const int n = s.rows.size();
    double content = n * l.rowH + qMax(0, n - 1) * l.rowGap;
    if (s.kind == "versus") {
        const int sides = qBound(2, int(s.sides.size()), 3);
        l.sidesH = qMax(l.iconS * 0.8, 40.0) + 14;
        l.rowH = sides == 2 ? 34 + l.barH * 0.6 : 32 + sides * (l.barH * 0.38 + 5);
        l.winnerH = s.showWinner ? 62 : 0;
        content = l.sidesH + n * l.rowH + qMax(0, n - 1) * l.rowGap
                  + (l.winnerH > 0 ? l.winnerH + kRowGap : 0);
    } else if (s.kind == "verdict") {
        content = (s.tier.isEmpty() ? 0 : 196) + (s.verdictText.isEmpty() ? 0 : 76)
                  + (s.subtitle.isEmpty() ? 0 : 42);
    } else if (s.kind == "match") {
        content = (s.roundLabel.isEmpty() ? 0 : 44) + qMax(170.0, l.iconS * 1.7 + 96);
    } else if (guest) {
        l.width = 560 * qBound(40.0, s.panelWidth, 250.0) / 100.0;
        content = 104 * qBound(30.0, s.titleHeight, 300.0) / 100.0;
    }
    const double height = l.rowsTop + content + l.pad;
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
    double y = (frame.height() - h) / 2.0;
    if (guest) // a name strip sits low, like a lower third
        y = frame.height() - h - margin * 1.6;
    l.panel = QRectF(x, y, w, h);
    return l;
}

QRectF panelRect(const Card &s, const QSize &frame)
{
    return layoutFor(s, frame).panel;
}

// Patti'studio: one track mask can serve several cards only when their
// rounded rectangles coincide. Use the same layout calculation as renderMask.
bool samePanelMask(const Card &a, const Card &b, const QSize &frame)
{
    const Layout first = layoutFor(a, frame);
    const Layout second = layoutFor(b, frame);
    return first.panel == second.panel && qFuzzyCompare(a.radius * first.k, b.radius * second.k);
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
    // Patti'studio: overlapping contours in display typefaces must stay filled.
    path.setFillRule(Qt::WindingFill);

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
            // Pixel art (a game sprite or icon of a few dozen pixels) stays
            // crisp when blown up: whole pixels, no smoothing.
            const bool pixelArt = qMax(image.width(), image.height()) <= 128
                                  && target.width() >= image.width() * 1.9;
            p.save();
            if (pixelArt)
                p.setRenderHint(QPainter::SmoothPixmapTransform, false);
            p.drawImage(target, image);
            p.restore();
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

// Patti'studio: a Before/After change on a bar (Card::showChange).
struct BarChange
{
    bool on{false};
    double from{0.0};   ///< the old level, 0..1
    double target{0.0}; ///< the new level, 0..1
    double t{0.0};      ///< seconds since the bar began to move
};

static void drawBar(QPainter &p, const Card &s, const QRectF &bar, const QColor &c, double fill,
                    double velocity, bool moving, double seconds, int seed, double k,
                    const BarChange &change = {})
{
    const double radius = s.barRadius * k;
    const bool segments = s.barEffect == "segments";
    const bool thin = s.panelEffect == "clean" || s.panelEffect == "cinema"
                      || s.panelEffect == "pop" || s.panelEffect == "circuit";
    const double inset = thin ? qMin(2 * k, bar.height() * .12) : 2 * k;
    QRectF inner = bar.adjusted(inset, inset, -inset, -inset);
    QPainterPath clip;
    // Where a share of the bar ends. Separate cells fill one after another:
    // 7.5 of 10 is seven full cells and half of the eighth.
    std::function<double(double)> xAt;
    if (segments) {
        const int count = qBound(2, s.tickCount, 20);
        const double gap = qMax(2.0 * k, bar.width() * 0.009);
        const double cell = (bar.width() - gap * (count - 1)) / count;
        const double cellRadius = qMin(radius, cell * 0.25);
        // Many small outlines read heavier than one: a softer edge per cell.
        QColor edge = s.borderColor;
        edge.setAlpha(edge.alpha() * 150 / 255);
        p.setPen(s.barBorder > 0 ? QPen(edge, s.barBorder * k) : Qt::NoPen);
        p.setBrush(s.barTrackColor);
        const double pad = qMin(inset, cell * 0.15);
        for (int i = 0; i < count; ++i) {
            const QRectF box(bar.left() + i * (cell + gap), bar.top(), cell, bar.height());
            p.drawRoundedRect(box, cellRadius, cellRadius);
            clip.addRoundedRect(box.adjusted(pad, pad, -pad, -pad), cellRadius * 0.6,
                                cellRadius * 0.6);
        }
        inner = QRectF(bar.left() + pad, bar.top() + pad, bar.width() - 2 * pad,
                       bar.height() - 2 * pad);
        const double left = bar.left() + pad;
        xAt = [=](double f) {
            const double cells = qBound(0.0, f, 1.0) * count;
            const int whole = qMin(count - 1, int(cells));
            return left + whole * (cell + gap) + (cells - whole) * (cell - 2 * pad);
        };
    } else {
        p.setPen(s.barBorder > 0 ? QPen(s.borderColor, s.barBorder * k) : Qt::NoPen);
        p.setBrush(s.barTrackColor);
        p.drawRoundedRect(bar, radius, radius);
        clip.addRoundedRect(inner, radius * 0.6, radius * 0.6);
        xAt = [inner](double f) { return inner.left() + inner.width() * qBound(0.0, f, 1.0); };
    }
    auto span = [&](double a, double b) {
        const double x0 = xAt(qMin(a, b)), x1 = xAt(qMax(a, b));
        return QRectF(x0, inner.top(), x1 - x0, inner.height());
    };
    auto gloss = [&](const QRectF &r) {
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        g.setColorAt(0, QColor(255, 255, 255, 60));
        g.setColorAt(0.5, QColor(255, 255, 255, 10));
        g.setColorAt(0.51, QColor(0, 0, 0, 0));
        g.setColorAt(1, QColor(0, 0, 0, 40));
        p.setBrush(g);
        p.drawRect(r);
    };
    const bool gain = change.on && change.target > change.from + 1e-4;
    const bool loss = change.on && change.target < change.from - 1e-4;
    if (fill > 0.002) {
        const QRectF filled(inner.left(), inner.top(), xAt(fill) - inner.left(), inner.height());
        p.save();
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
            } else if (segments && s.panelEffect == "prism") {
                QLinearGradient g(bar.topLeft(), bar.topRight());
                g.setColorAt(0, s.accentColor.isValid() ? s.accentColor : c.darker(150));
                g.setColorAt(.82, c);
                g.setColorAt(1, c.lighter(140));
                p.setBrush(g);
            } else if (segments) {
                // Each cell lit from below, a little brighter at the top.
                QLinearGradient g(filled.topLeft(), filled.bottomLeft());
                g.setColorAt(0, c.lighter(130));
                g.setColorAt(0.55, c);
                g.setColorAt(1, c.darker(140));
                p.setBrush(g);
            } else {
                QLinearGradient g(filled.topLeft(), filled.topRight());
                g.setColorAt(0, c.darker(170));
                g.setColorAt(1, s.barEffect == "glow" ? c.lighter(115) : c);
                p.setBrush(g);
            }
            p.drawRect(filled);
            if (gain && fill > change.from) {
                // The gain in the up color.
                p.setBrush(s.upColor);
                p.drawRect(span(change.from, fill));
            } else if (loss && fill > change.target) {
                // The part that is about to go turns the down color first.
                QColor down = s.downColor;
                down.setAlpha(qBound(0, int(235 * qMin(1.0, change.t * 6.0)), 255));
                p.setBrush(down);
                p.drawRect(span(change.target, qMin(fill, change.from)));
            }
            // A glossy top half on every style.
            gloss(filled);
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
            if ((s.barEffect == "glow" || segments) && moving) {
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
    if (loss && fill < change.from) {
        // What was lost: a fading red ghost between the new and the old level.
        const double settled = qMax(0.0, change.t - kLossHoldSeconds - s.fillSeconds);
        const double fade = moving ? 1.0 : 0.3 + 0.7 * qExp(-settled * 3.0);
        p.save();
        p.setClipPath(clip);
        p.setPen(Qt::NoPen);
        QColor ghost = s.downColor;
        ghost.setAlpha(qBound(0, int(190 * fade), 255));
        p.setBrush(ghost);
        p.drawRect(span(qMax(fill, 0.0), change.from));
        p.restore();
        if (moving) {
            // Red sparks fly off the retracting edge.
            const double edgeX = xAt(fill);
            p.save();
            p.setPen(Qt::NoPen);
            for (int j = 0; j < 9; ++j) {
                const double r1 = std::fmod((seed * 11 + j) * 0.6180339, 1.0);
                const double r2 = std::fmod((seed * 5 + j) * 0.7548776, 1.0);
                const double life = std::fmod(change.t * 2.6 + r1, 1.0);
                const double size = (1.5 + 2.5 * r2) * k * (1.0 - life * 0.6);
                const QPointF at(edgeX + (6 + 28 * r2) * k * life,
                                 bar.center().y() + (r1 - 0.5) * bar.height()
                                     - (10 + 26 * r1) * k * life);
                QColor spark = j % 3 ? s.downColor : s.downColor.lighter(150);
                spark.setAlpha(qBound(0, int(230 * (1.0 - life)), 255));
                p.setBrush(spark);
                p.drawRect(QRectF(at.x() - size / 2, at.y() - size / 2, size, size));
            }
            p.restore();
        }
    }
    if (change.on && (gain || loss)) {
        // A thin trace stays at the old level.
        const double x = xAt(change.from);
        p.save();
        QColor trace = s.borderColor;
        trace.setAlpha(200);
        p.setPen(QPen(QColor(0, 0, 0, 160), 4.0 * k));
        p.drawLine(QPointF(x, bar.top() - 3 * k), QPointF(x, bar.bottom() + 3 * k));
        p.setPen(QPen(trace, 2.0 * k));
        p.drawLine(QPointF(x, bar.top() - 3 * k), QPointF(x, bar.bottom() + 3 * k));
        p.restore();
    }
    if (s.ticks && !segments) {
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

// ---- Other kinds of card ----------------------------------------------

static QRectF unitRect(const Layout &l, double x, double y, double w, double h)
{
    return QRectF(l.panel.left() + x * l.k, l.panel.top() + y * l.k, w * l.k, h * l.k);
}

static QColor sideColor(const Card &s, int side)
{
    if (side < s.sideColors.size() && s.sideColors.at(side).isValid())
        return s.sideColors.at(side);
    static const QColor fallback[] = {QColor("#f2b632"), QColor("#4fa3ff"), QColor("#b06cff")};
    return side == 0 ? s.barFillColor : fallback[qBound(0, side, 2)];
}

static int rowValue(const Row &row, int side)
{
    return side == 0 ? row.value : side == 1 ? row.valueB : row.valueC;
}

static void drawNumber(QPainter &p, const Card &s, const QRectF &rect, double value, double px,
                       double k, double seconds, const QString &align)
{
    TextStyle style = s.valueStyle;
    style.align = align;
    const double shown = value * s.valueMax / 100.0;
    const QString number = s.valueMax < 20 ? QString::number(shown, 'f', 1)
                                           : QString::number(qRound(shown));
    drawText(p, rect, style, s.valuePrefix + number + s.valueSuffix, px, k, seconds);
}

// A comparison: 2 sides mirrored around the middle, or 3 sides stacked.
static void paintVersus(QPainter &p, const Card &s, const Layout &l, double seconds)
{
    const double k = l.k;
    const int sides = qBound(2, int(s.sides.size()), 3);
    const double top = l.rowsTop;
    const double innerW = l.width - 2 * l.pad;
    const double start = contentStart(s);

    // Side names with their icons, and a VS mark between two sides.
    {
        p.save();
        const Look look = lookAt(s.iconAnim, seconds - start, k);
        const QRectF row = unitRect(l, l.pad, top, innerW, l.sidesH - 14);
        if (applyLook(p, look, row.center())) {
            const double iconS = l.sidesH - 14;
            if (sides == 2) {
                for (int side = 0; side < 2; ++side) {
                    const bool left = side == 0;
                    const double iconX = left ? l.pad : l.width - l.pad - iconS;
                    const QRectF box = unitRect(l, iconX, top, iconS, iconS);
                    drawBox(p, box, s.iconShape == "none" ? "rounded" : s.iconShape,
                            s.iconBoxColor, sideColor(s, side), 2.5, k);
                    drawIcon(p, s.sideIcons.value(side), box, s.labelStyle.color);
                    TextStyle name = s.labelStyle;
                    name.align = left ? "left" : "right";
                    name.color = sideColor(s, side).lighter(115);
                    const double nameX = left ? l.pad + iconS + 10 : l.width / 2 + 34;
                    drawText(p, unitRect(l, nameX, top, l.width / 2 - 34 - l.pad - iconS - 10, iconS),
                             name, s.sides.value(side), kLabelPx * 1.05, k, seconds);
                }
                const QRectF vs = unitRect(l, l.width / 2 - 26, top + (iconS - 52) / 2, 52, 52);
                drawBox(p, vs, "circle", s.titleBoxColor, s.borderColor, 2.5, k);
                TextStyle mark = s.titleStyle;
                mark.align = "center";
                drawText(p, vs, mark, QStringLiteral("VS"), 26, k, seconds);
            } else {
                const double chipW = (innerW - (sides - 1) * 10) / sides;
                for (int side = 0; side < sides; ++side) {
                    const double x = l.pad + side * (chipW + 10);
                    const QRectF chip = unitRect(l, x, top, chipW, iconS);
                    drawBox(p, chip, "rounded", s.iconBoxColor, sideColor(s, side), 2.5, k);
                    const QRectF icon = unitRect(l, x + 4, top + 4, iconS - 8, iconS - 8);
                    drawIcon(p, s.sideIcons.value(side), icon, s.labelStyle.color);
                    TextStyle name = s.labelStyle;
                    name.color = sideColor(s, side).lighter(115);
                    drawText(p, unitRect(l, x + iconS, top, chipW - iconS - 6, iconS), name,
                             s.sides.value(side), kLabelPx * 0.8, k, seconds);
                }
            }
        }
        p.restore();
    }

    // One row per stat; each side's bar fills to its value.
    QVector<int> wins(sides, 0);
    double lastFill = 0;
    for (int i = 0; i < s.rows.size(); ++i) {
        const Row &row = s.rows.at(i);
        const double y = top + l.sidesH + i * (l.rowH + l.rowGap);
        const double begin = rowStart(s, i);
        const double t = s.fillSeconds > 0 ? (seconds - begin) / s.fillSeconds : 1.0;
        const double progress = fillProgress(s, seconds - begin);
        const double velocity = (fillProgress(s, seconds - begin + 0.02) - progress) / 0.02;
        lastFill = begin + s.fillSeconds;
        int best = 0;
        for (int side = 1; side < sides; ++side)
            if (rowValue(row, side) > rowValue(row, best))
                best = side;
        bool tie = false;
        for (int side = 0; side < sides; ++side)
            tie = tie || (side != best && rowValue(row, side) == rowValue(row, best));
        if (!tie)
            ++wins[best];
        const bool settled = t >= 1.0;

        p.save();
        const Look look = lookAt(s.labelAnim, seconds - begin, k);
        const QRectF rowRect = unitRect(l, l.pad, y, innerW, l.rowH);
        if (!applyLook(p, look, rowRect.center())) {
            p.restore();
            continue;
        }
        const double labelH = 28;
        TextStyle label = s.labelStyle;
        label.align = sides == 2 ? "center" : "left";
        const QString text = row.icon.isEmpty() || isImagePath(row.icon)
                                 ? row.label
                                 : row.icon + QStringLiteral("  ") + row.label;
        drawText(p, unitRect(l, l.pad, y, innerW, labelH), label, text, kLabelPx * 0.82, k,
                 seconds, look.chars);
        const double numW = 62;
        if (sides == 2) {
            const double barH = l.barH * 0.6;
            const double half = (innerW - 2 * numW - 16) / 2;
            for (int side = 0; side < 2; ++side) {
                const bool left = side == 0;
                const double value = rowValue(row, side) * progress / 100.0;
                const QRectF bar = unitRect(l, left ? l.pad + numW : l.width / 2 + 8,
                                            y + labelH + 2, half, barH);
                const QColor color = sideColor(s, side);
                p.save();
                if (left) {
                    // Mirrored: the left bar fills from the middle outwards.
                    p.translate(bar.center());
                    p.scale(-1, 1);
                    p.translate(-bar.center());
                }
                if (settled && !tie && side == best) {
                    QColor halo = color;
                    halo.setAlpha(60);
                    p.setPen(Qt::NoPen);
                    p.setBrush(halo);
                    p.drawRoundedRect(bar.adjusted(-4 * k, -4 * k, 4 * k, 4 * k),
                                      (s.barRadius + 4) * k, (s.barRadius + 4) * k);
                }
                drawBar(p, s, bar, color, qBound(0.0, value, 1.0),
                        velocity * rowValue(row, side) / 100.0, t < 1.0, seconds, i * 3 + side, k);
                p.restore();
                const QRectF num = unitRect(l, left ? l.pad : l.width - l.pad - numW + 4,
                                            y + labelH + 2, numW - 4, barH);
                drawNumber(p, s, num, rowValue(row, side) * progress, kLabelPx * 0.85, k,
                           seconds, left ? "left" : "right");
            }
        } else {
            const double barH = l.barH * 0.38;
            for (int side = 0; side < sides; ++side) {
                const double by = y + labelH + side * (barH + 5);
                const QRectF bar = unitRect(l, l.pad, by, innerW - numW, barH);
                const QColor color = sideColor(s, side);
                if (settled && !tie && side == best) {
                    QColor halo = color;
                    halo.setAlpha(60);
                    p.setPen(Qt::NoPen);
                    p.setBrush(halo);
                    p.drawRoundedRect(bar.adjusted(-3 * k, -3 * k, 3 * k, 3 * k),
                                      (s.barRadius + 3) * k, (s.barRadius + 3) * k);
                }
                drawBar(p, s, bar, color, qBound(0.0, rowValue(row, side) * progress / 100.0, 1.0),
                        velocity * rowValue(row, side) / 100.0, t < 1.0, seconds, i * 3 + side, k);
                drawNumber(p, s, unitRect(l, l.width - l.pad - numW + 6, by, numW - 6, barH),
                           rowValue(row, side) * progress, kLabelPx * 0.7, k, seconds, "right");
            }
        }
        p.restore();
    }

    // The winner: the side that is ahead in the most stats.
    if (l.winnerH > 0) {
        int best = 0;
        for (int side = 1; side < sides; ++side)
            if (wins.at(side) > wins.at(best))
                best = side;
        bool draw = false;
        for (int side = 0; side < sides; ++side)
            draw = draw || (side != best && wins.at(side) == wins.at(best));
        const double y = top + l.sidesH + s.rows.size() * (l.rowH + l.rowGap) - l.rowGap + kRowGap;
        const QRectF box = unitRect(l, l.pad, y, innerW, l.winnerH);
        Animation anim = s.badgeAnim;
        if (anim.type == "none")
            anim.type = QStringLiteral("fade");
        const Look look = lookAt(anim, seconds - lastFill - 0.15, k);
        p.save();
        if (applyLook(p, look, box.center())) {
            const QColor color = draw ? s.titleBoxColor : sideColor(s, best);
            drawBox(p, box, "rounded", color.darker(draw ? 100 : 160), color, 3.0, k);
            TextStyle style = s.titleStyle;
            style.align = "center";
            const QString text = draw ? QObject::tr("DRAW")
                                      : QObject::tr("WINNER: %1").arg(s.sides.value(best));
            drawText(p, box, style, text, 34, k, seconds);
        }
        p.restore();
    }
}

// A verdict: a big tier letter, then a stamp like WORTH IT!, then a line.
static void paintVerdict(QPainter &p, const Card &s, const Layout &l, double seconds)
{
    const double k = l.k;
    double y = l.rowsTop;
    const double reveal = rowStart(s, 0) + 0.1;
    if (!s.tier.isEmpty()) {
        const double size = 170;
        const QRectF box = unitRect(l, (l.width - size) / 2, y + 8, size, size);
        Animation anim = s.badgeAnim;
        if (anim.type == "none")
            anim.type = QStringLiteral("pop");
        anim.duration = qMax(anim.duration, 0.45);
        Look look = lookAt(anim, seconds - reveal, k);
        p.save();
        if (applyLook(p, look, box.center())) {
            const QColor color = tierColor(s.tier);
            // A soft glow that breathes after it lands.
            const double after = seconds - reveal - anim.duration;
            const double breathe = after > 0 ? 0.5 + 0.5 * qSin(2 * M_PI * 0.6 * after) : 0.0;
            for (int g = 4; g >= 1; --g) {
                QColor halo = color;
                halo.setAlpha(int(18 + 14 * breathe));
                p.setPen(Qt::NoPen);
                p.setBrush(halo);
                const double grow = g * 6 * k;
                p.drawRoundedRect(box.adjusted(-grow, -grow, grow, grow), 26 * k + grow, 26 * k + grow);
            }
            QLinearGradient fill(box.topLeft(), box.bottomLeft());
            fill.setColorAt(0, color.lighter(130));
            fill.setColorAt(1, color.darker(140));
            p.setBrush(fill);
            p.setPen(QPen(color.lighter(160), 4 * k));
            p.drawRoundedRect(box, 26 * k, 26 * k);
            TextStyle letter = s.titleStyle;
            letter.align = "center";
            letter.size = 100;
            letter.color = Qt::white;
            letter.outlineWidth = 3;
            letter.outline = color.darker(250);
            letter.effect = QStringLiteral("none");
            drawText(p, box.adjusted(0, -10 * k, 0, 0), letter, s.tier, 130, k, seconds);
            TextStyle small = s.labelStyle;
            small.align = "center";
            small.color = QColor(255, 255, 255, 220);
            drawText(p, QRectF(box.left(), box.bottom() - 40 * k, box.width(), 34 * k), small,
                     QObject::tr("TIER"), 20, k, seconds);
        }
        p.restore();
        y += 196;
    }
    if (!s.verdictText.isEmpty()) {
        const QRectF stamp = unitRect(l, l.pad + 30, y + 6, l.width - 2 * l.pad - 60, 60);
        Animation anim{QStringLiteral("zoom"), 0.0, 0.3};
        const Look look = lookAt(anim, seconds - reveal - 0.45, k);
        p.save();
        if (applyLook(p, look, stamp.center())) {
            // Tilted like a rubber stamp.
            p.translate(stamp.center());
            p.rotate(-4);
            p.translate(-stamp.center());
            const QColor color = s.verdictGood ? s.upColor : s.downColor;
            QColor fill = color;
            fill.setAlpha(60);
            drawBox(p, stamp, "rounded", fill, color, 4.0, k);
            TextStyle style = s.titleStyle;
            style.align = "center";
            style.color = color.lighter(130);
            style.effect = QStringLiteral("none");
            style.outlineWidth = 2;
            style.outline = color.darker(250);
            drawText(p, stamp, style, s.verdictText, 38, k, seconds);
        }
        p.restore();
        y += 76;
    }
    if (!s.subtitle.isEmpty()) {
        p.save();
        const QRectF line = unitRect(l, l.pad, y, l.width - 2 * l.pad, 38);
        if (applyLook(p, lookAt(s.labelAnim, seconds - reveal - 0.6, k), line.center()))
            drawText(p, line, s.labelStyle, s.subtitle, kLabelPx * 0.9, k, seconds);
        p.restore();
    }
}

// A tournament match: two players, a score that counts up, then the winner.
static void paintMatch(QPainter &p, const Card &s, const Layout &l, double seconds)
{
    const double k = l.k;
    double y = l.rowsTop;
    const double begin = rowStart(s, 0);
    if (!s.roundLabel.isEmpty()) {
        p.save();
        const QRectF line = unitRect(l, l.pad, y, l.width - 2 * l.pad, 36);
        if (applyLook(p, lookAt(s.labelAnim, seconds - begin + 0.1, k), line.center())) {
            TextStyle style = s.labelStyle;
            style.color = s.borderColor.lighter(120);
            style.spacing = qMax(style.spacing, 3.0);
            drawText(p, line, style, s.roundLabel, kLabelPx * 0.75, k, seconds);
        }
        p.restore();
        y += 44;
    }
    const double avatar = qMax(64.0, l.iconS * 1.7);
    const double sideW = (l.width - 2 * l.pad - 120) / 2;
    const double progress = fillProgress(s, seconds - begin - 0.2);
    const double revealT = seconds - begin - 0.2 - s.fillSeconds - 0.1;
    const QStringList names{s.playerA, s.playerB};
    const QStringList teams{s.teamA, s.teamB};
    const QStringList icons{s.iconA, s.iconB};
    const int scores[2] = {s.scoreA, s.scoreB};
    for (int side = 0; side < 2; ++side) {
        const bool left = side == 0;
        const double x = left ? l.pad : l.width - l.pad - sideW;
        const QRectF area = unitRect(l, x, y, sideW, avatar + 90);
        Animation anim = s.iconAnim;
        if (anim.type == "none" || anim.type == "pop")
            anim.type = left ? QStringLiteral("slideLeft") : QStringLiteral("slideRight");
        Look look = lookAt(anim, seconds - begin, k);
        const bool won = s.winner == side + 1 && revealT > 0;
        const bool lost = s.winner != 0 && s.winner != side + 1 && revealT > 0;
        if (lost)
            look.opacity *= 1.0 - 0.45 * qMin(1.0, revealT / 0.3);
        p.save();
        if (applyLook(p, look, area.center())) {
            const QColor color = sideColor(s, side);
            const QRectF box = unitRect(l, x + (sideW - avatar) / 2, y, avatar, avatar);
            if (won) {
                const double pulse = 0.5 + 0.5 * qSin(2 * M_PI * 1.2 * revealT);
                for (int g = 4; g >= 1; --g) {
                    QColor halo = s.upColor;
                    halo.setAlpha(int(20 + 20 * pulse));
                    p.setPen(Qt::NoPen);
                    p.setBrush(halo);
                    const double grow = g * 5 * k;
                    p.drawEllipse(box.adjusted(-grow, -grow, grow, grow));
                }
            }
            drawBox(p, box, "circle", s.iconBoxColor, won ? s.upColor : color, 4.0, k);
            drawIcon(p, icons.at(side), box.adjusted(8 * k, 8 * k, -8 * k, -8 * k),
                     s.labelStyle.color);
            drawText(p, unitRect(l, x, y + avatar + 6, sideW, 40), s.labelStyle, names.at(side),
                     kLabelPx * 1.1, k, seconds);
            TextStyle team = s.labelStyle;
            team.color = color.lighter(120);
            team.weight = 500;
            drawText(p, unitRect(l, x, y + avatar + 46, sideW, 30), team, teams.at(side),
                     kLabelPx * 0.7, k, seconds);
            if (won) {
                // A WINNER ribbon over the avatar.
                const Look ribbon = lookAt({QStringLiteral("pop"), 0.0, 0.35}, revealT, k);
                const QRectF tag = unitRect(l, x + (sideW - 120) / 2, y - 14, 120, 30);
                p.save();
                if (applyLook(p, ribbon, tag.center())) {
                    drawBox(p, tag, "rounded", s.upColor, s.upColor.lighter(140), 2.0, k);
                    TextStyle style = s.titleStyle;
                    style.align = "center";
                    style.color = Qt::white;
                    style.effect = QStringLiteral("none");
                    drawText(p, tag, style, QObject::tr("WINNER"), 18, k, seconds);
                }
                p.restore();
            }
        }
        p.restore();
        // The score counts up next to the VS.
        const double scoreX = left ? l.width / 2 - 60 : l.width / 2 + 20;
        const QRectF score = unitRect(l, scoreX, y + avatar / 2 - 30, 40, 60);
        p.save();
        if (applyLook(p, lookAt(s.labelAnim, seconds - begin - 0.2, k), score.center())) {
            TextStyle style = s.titleStyle;
            style.align = "center";
            style.color = won ? s.upColor.lighter(130) : style.color;
            drawText(p, score, style, QString::number(qRound(scores[side] * progress)), 56, k,
                     seconds);
        }
        p.restore();
    }
    const QRectF vs = unitRect(l, l.width / 2 - 20, y + avatar / 2 - 18, 40, 36);
    p.save();
    if (applyLook(p, lookAt(s.titleAnim, seconds - begin, k), vs.center())) {
        TextStyle style = s.labelStyle;
        style.align = "center";
        style.color = s.borderColor;
        drawText(p, vs, style, QStringLiteral(":"), 40, k, seconds);
    }
    p.restore();
}

// A guest's name strip: icon, a small word (WITH), the name and a line.
static void paintGuest(QPainter &p, const Card &s, const Layout &l, double seconds)
{
    const double k = l.k;
    const double h = l.panel.height() / k - 2 * l.pad;
    double x = l.pad;
    const double start = contentStart(s);
    if (!s.headerIcon.isEmpty()) {
        const QRectF box = unitRect(l, l.pad, l.pad, h, h);
        p.save();
        if (applyLook(p, lookAt(s.iconAnim, seconds - start, k), box.center())) {
            drawBox(p, box, s.iconShape == "none" ? "rounded" : s.iconShape, s.iconBoxColor,
                    s.borderColor, 2.5, k);
            drawIcon(p, s.headerIcon, box.adjusted(6 * k, 6 * k, -6 * k, -6 * k),
                     s.labelStyle.color);
        }
        p.restore();
        x += h + 16;
    }
    const double w = l.width - l.pad - x;
    // A colored accent bar on the left of the text.
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(s.barFillColor);
    const double grow = qBound(0.0, (seconds - start) / 0.35, 1.0);
    p.drawRoundedRect(unitRect(l, x, l.pad + h * (1 - grow) / 2, 5, h * grow), 2 * k, 2 * k);
    p.restore();
    x += 16;
    p.save();
    const Look look = lookAt(s.titleAnim, seconds - start, k);
    const QRectF text = unitRect(l, x, l.pad, w - 16, h);
    if (applyLook(p, look, text.center())) {
        TextStyle tag = s.labelStyle;
        tag.align = "left";
        tag.color = s.barFillColor;
        tag.spacing = qMax(tag.spacing, 3.0);
        tag.upper = true;
        const bool hasSub = !s.subtitle.isEmpty();
        if (!s.tag.isEmpty())
            drawText(p, unitRect(l, x, l.pad, w - 16, h * 0.26), tag, s.tag, 20, k, seconds);
        TextStyle name = s.titleStyle;
        name.align = "left";
        drawText(p, unitRect(l, x, l.pad + h * 0.22, w - 16, h * (hasSub ? 0.5 : 0.78)), name,
                 s.title, 46 * h / 104, k, seconds, look.chars);
        if (hasSub) {
            TextStyle sub = s.labelStyle;
            sub.align = "left";
            sub.weight = 500;
            drawText(p, unitRect(l, x, l.pad + h * 0.72, w - 16, h * 0.28), sub, s.subtitle, 22,
                     k, seconds, look.chars);
        }
    }
    p.restore();
}

// Patti'studio: two built-in badges. Users can replace either with their
// class image or an emoji without needing an external asset pack.
static void drawClassBadge(QPainter &p, const QString &symbol, const QRectF &target)
{
    p.save();
    p.translate(target.topLeft());
    p.scale(target.width() / 108, target.height() / 108);
    const QColor ink("#0c1425");
    p.setPen(QPen(ink, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (symbol == ":wing:") {
        QLinearGradient silver(24, 14, 81, 88);
        silver.setColorAt(0, "#c3ecff");
        silver.setColorAt(0.35, "#ffffff");
        silver.setColorAt(0.65, "#85beea");
        silver.setColorAt(1, "#27477b");
        p.setBrush(silver);
        p.drawPolygon(QPolygonF{{13, 86}, {27, 58}, {22, 47}, {47, 43}, {43, 32},
                                {94, 13}, {83, 40}, {72, 42}, {76, 51}, {60, 56},
                                {62, 66}, {38, 72}, {29, 89}});
        p.setPen(QPen(QColor("#37588c"), 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(26, 76, 85, 23);
        p.drawLine(45, 59, 71, 50);
        p.drawLine(59, 46, 80, 36);
        p.setBrush(QColor("#53d8ff"));
        p.setPen(QPen(ink, 3));
        p.drawPolygon(QPolygonF{{26, 63}, {39, 77}, {23, 95}, {10, 81}});
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawPolygon(QPolygonF{{26, 68}, {28, 78}, {15, 81}});
    } else {
        QLinearGradient dark(0, 29, 0, 100);
        dark.setColorAt(0, "#503641");
        dark.setColorAt(1, "#160e19");
        p.setBrush(dark);
        p.setPen(QPen(QColor("#11151c"), 3));
        QPainterPath pad;
        pad.moveTo(54, 45);
        pad.cubicTo(39, 45, 17, 71, 21, 84);
        pad.cubicTo(26, 99, 42, 86, 54, 86);
        pad.cubicTo(66, 86, 82, 99, 87, 84);
        pad.cubicTo(91, 71, 69, 45, 54, 45);
        p.drawPath(pad);
        for (int i = 0; i < 4; ++i) {
            const bool outer = i == 0 || i == 3;
            p.save();
            p.translate(outer ? (i == 0 ? 19 : 89) : (i == 1 ? 42 : 66), outer ? 44 : 26);
            p.rotate((i < 2 ? -1 : 1) * (outer ? 26 : 9));
            p.setBrush(QColor("#281b28"));
            p.drawEllipse(QRectF(-8, -13, 16, 26));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#996774"));
            p.drawEllipse(QRectF(-5, -9, 4, 8));
            p.restore();
        }
    }
    p.restore();
}

// Patti'studio: render from the requested time, never from playback history.
// Scrubbing backwards, jumping and parallel export all give the same score.
static void paintBoard(QPainter &p, const Card &s, const Layout &l, double seconds)
{
    const qint64 us = qRound64(seconds * 1000000);
    const auto current = s.scoreAt(us);
    auto it = s.scores.upperBound(us);
    const bool initial = it == s.scores.cbegin();
    const qint64 start = initial ? 0 : (--it).key();
    const auto previous = initial ? current : s.scoreAt(start - 1);
    const double t = initial ? 1 : qBound(0.0, (us - start) / (s.scoreSeconds * 1000000), 1.0);
    const double ease = 1.0 - std::pow(1.0 - t, 3);
    const double pulse = std::sin(t * 3.141592653589793);
    const double k = l.k;
    const double width = l.width;
    const double middle = width / 2;
    const double slot = middle - 108 - 18;
    p.save();
    p.translate(l.panel.topLeft());
    p.scale(k, k);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, width, 108), s.radius, s.radius);
    p.setClipPath(clip, Qt::IntersectClip);
    p.setPen(Qt::NoPen);
    if (s.panelFill) {
        p.save();
        p.setOpacity(s.panelOpacity / 100);
        if (s.panelEffect == "shadow")
            p.fillRect(QRectF(0, 0, width, 108), QColor(0, 0, 0, 80));
        if (s.panelEffect == "arena") {
            QLinearGradient field(0, 0, width, 108);
            field.setColorAt(0, s.upColor.darker(260));
            field.setColorAt(0.48, s.panelColor.darker(160));
            field.setColorAt(1, s.downColor.darker(260));
            p.fillRect(QRectF(0, 0, width, 108), field);
            p.setPen(QPen(QColor(255, 255, 255, 18), 1.5));
            for (int x = 108; x < width - 50; x += 12)
                p.drawLine(QPointF(x, 0), QPointF(x - 54, 108));
            p.setPen(Qt::NoPen);
        } else if (s.panelEffect == "gradient") {
            QLinearGradient metal(0, 0, width, 0);
            metal.setColorAt(0, s.panelColor.darker(180));
            metal.setColorAt(0.5, s.panelColor.lighter(175));
            metal.setColorAt(1, s.panelColor.darker(180));
            p.fillRect(QRectF(0, 0, width, 108), metal);
        } else {
            p.fillRect(QRectF(0, 0, width, 108), s.panelColor);
        }
        if (isImagePath(s.panelImage)) {
            const auto image = loadIcon(s.panelImage);
            p.setOpacity(p.opacity() * s.panelImageOpacity / 100);
            p.drawImage(QRectF(108, 0, width - 216, 108), image);
        }
        if (s.panelEffect == "glass") {
            QLinearGradient gloss(0, 0, 0, 108);
            gloss.setColorAt(0, QColor(255, 255, 255, 80));
            gloss.setColorAt(0.47, QColor(255, 255, 255, 26));
            gloss.setColorAt(0.48, Qt::transparent);
            p.fillRect(QRectF(0, 0, width, 108), gloss);
        }
        p.restore();
    }
    for (int side = 0; side < 2; ++side) {
        const QColor accent = side ? s.downColor : s.upColor;
        const int score = side ? current.second : current.first;
        const int old = side ? previous.second : previous.first;
        const bool active = score != old && t < 1;
        const QRectF icon(side ? width - 108 : 0, 0, 108, 108);
        const QRectF number(side ? middle + 18 : 108, 0, slot, 108);
        const QString symbol = side ? s.iconB : s.iconA;
        QLinearGradient band(icon.topLeft(), icon.bottomRight());
        band.setColorAt(0, accent.lighter(130));
        band.setColorAt(1, accent.darker(150));
        p.fillRect(icon, band);
        p.save();
        p.setClipRect(icon, Qt::IntersectClip);
        const double diameter = 108 * s.iconSize / 100;
        QRectF target(0, 0, diameter, diameter);
        target.moveCenter(icon.center());
        if (symbol == ":wing:" || symbol == ":paw:") {
            drawClassBadge(p, symbol, target);
        } else if (isImagePath(symbol)) {
            const auto image = loadIcon(symbol);
            QSizeF fit = image.size();
            fit.scale(target.size(), Qt::KeepAspectRatio);
            target.setSize(fit);
            target.moveCenter(icon.center());
            p.setRenderHint(QPainter::SmoothPixmapTransform, false);
            p.drawImage(target, image);
        } else if (!symbol.contains('/') && !symbol.contains('\\')) {
            drawIcon(p, symbol, target, Qt::white);
        }
        p.restore();
        p.fillRect(QRectF(number.left(), 104, number.width(), 4), accent);
        if (active && s.scoreFlash) {
            QColor light = accent;
            light.setAlphaF(0.56 * (1 - ease));
            p.fillRect(number, light);
            p.fillRect(icon, QColor(255, 255, 255, qRound(115 * (1 - ease))));
        }
        p.save();
        p.setClipRect(number, Qt::IntersectClip);
        auto digit = [&](int value, double y, double scale, double opacity) {
            p.save();
            p.setOpacity(opacity);
            p.translate(number.center() + QPointF(0, y));
            p.scale(scale, scale);
            const QRectF box(-slot / 2, -54, slot, 108);
            auto style = s.valueStyle;
            style.size = qMin(115.0, style.size);
            drawText(p, box, style, QString::number(value), 81, 1, 2.5 * (active ? t : 1));
            p.restore();
        };
        if (active && s.scoreMotion == "roll") {
            digit(old, -108 * ease, 1, 1 - ease);
            digit(score, 108 * (1 - ease), 1, 1);
        } else if (active && s.scoreMotion == "fade") {
            digit(old, 0, 1, 1 - ease);
            digit(score, 0, 1, ease);
        } else {
            digit(score, 0, active && s.scoreMotion == "pop" ? 1 + 0.20 * pulse : 1, 1);
        }
        if (active && s.scoreFlash && s.panelEffect == "arena") {
            // Sweep across the scoring side only. Both ends are transparent.
            const double x = number.left() - 64 + (slot + 128) * t;
            QLinearGradient glint(x - 28, 0, x + 28, 18);
            glint.setColorAt(0, Qt::transparent);
            glint.setColorAt(0.5, QColor(255, 255, 255, qRound(130 * pulse)));
            glint.setColorAt(1, Qt::transparent);
            p.fillRect(number, glint);
        }
        p.restore();
    }
    auto separator = s.valueStyle;
    separator.effect = "none";
    separator.size = 100;
    drawText(p, QRectF(middle - 22, 0, 44, 108), separator, s.separator, 55, 1, 0);
    if (s.borderWidth > 0) {
        p.setPen(QPen(s.borderColor, s.borderWidth * 2));
        p.setBrush(Qt::NoBrush);
        p.drawPath(clip);
    }
    p.restore();
}

void paint(QPainter &p, const Card &card, const QSize &frame, double seconds)
{
    if (card.kind == "scoreboard") {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        paintBoard(p, card, layoutFor(card, frame), seconds);
        p.restore();
        return;
    }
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
        if (s.panelEffect == "gradient" || s.panelEffect == "arena") {
            QLinearGradient g(panel.topLeft(), panel.bottomLeft());
            g.setColorAt(0, s.panelColor.lighter(125));
            g.setColorAt(1, s.panelColor.darker(130));
            p.setBrush(g);
        } else if (s.panelEffect == "glass") {
            QColor glass = s.panelColor;
            glass.setAlpha(qMin(glass.alpha(), 175));
            p.setBrush(glass);
        } else if (s.panelEffect == "metal") {
            // A soft drop shadow under a dark plate.
            for (int i = 5; i >= 1; --i) {
                p.setBrush(QColor(0, 0, 0, 20));
                const QRectF shadow = panel.translated(0, 5 * k).adjusted(-i * 2 * k, -i * 2 * k,
                                                                          i * 2 * k, i * 2 * k);
                p.drawRoundedRect(shadow, radius + i * 2 * k, radius + i * 2 * k);
            }
            QLinearGradient g(panel.topLeft(), panel.bottomLeft());
            g.setColorAt(0, s.panelColor.lighter(150));
            g.setColorAt(0.45, s.panelColor);
            g.setColorAt(1, s.panelColor.darker(160));
            p.setBrush(g);
        } else {
            p.setBrush(s.panelColor);
        }
        p.drawRoundedRect(panel, radius, radius);
        // Patti'studio: distinct frames for the series looks, drawn within the existing mask.
        if (s.panelEffect == "circuit" || s.panelEffect == "cinema" || s.panelEffect == "pop") {
            p.save();
            QPainterPath shape;
            shape.addRoundedRect(panel, radius, radius);
            p.setClipPath(shape, Qt::IntersectClip);
            const QColor accent = s.accentColor.isValid() ? s.accentColor : s.borderColor;
            const double w = panel.width(), h = panel.height();
            p.translate(panel.topLeft());
            if (s.panelEffect == "circuit") {
                p.fillRect(QRectF(0, 0, w * .55, 9 * k), s.barFillColor);
                p.fillRect(QRectF(w * .7, 0, w * .3, 9 * k), accent);
                p.setPen(QPen(accent, 4 * k));
                for (int i = 0; i < 5; ++i) {
                    const double x = w * (.59 + i * .021);
                    p.drawLine(QPointF(x, 0), QPointF(x - 7 * k, 12 * k));
                }
                p.fillRect(QRectF(0, h - 7 * k, w, 7 * k), s.barFillColor);
            } else if (s.panelEffect == "cinema") {
                QRadialGradient g(w / 2, 0, w);
                QColor warm = accent;
                warm.setAlpha(45);
                g.setColorAt(0, warm);
                g.setColorAt(1, Qt::transparent);
                p.fillRect(QRectF(0, 0, w, h), g);
                p.setPen(QPen(accent, k));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(QRectF(8*k, 8*k, w-16*k, h-16*k), radius*.5, radius*.5);
                p.setBrush(accent);
                for (double y : {8*k, h-8*k}) {
                    p.save();
                    p.translate(w/2, y);
                    p.rotate(45);
                    p.drawRect(QRectF(-4*k, -4*k, 8*k, 8*k));
                    p.restore();
                }
            } else {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 26));
                for (int i = 0; i < 9; ++i)
                    for (int j = 0; j < 9 - i; ++j)
                        p.drawEllipse(QPointF(w - 16*k*i, h - 16*k*j), 3*k, 3*k);
                p.setBrush(accent);
                p.drawEllipse(QPointF(0, 0), 53*k, 53*k);
                p.setBrush(s.barFillColor);
                p.drawEllipse(QPointF(w, h), 28*k, 28*k);
            }
            p.restore();
        }
        // Patti'studio: layered light and etched scoring marks for Prism.
        if (s.panelEffect == "prism") {
            p.save();
            QPainterPath bounds;
            bounds.addRoundedRect(panel, radius, radius);
            p.setClipPath(bounds, Qt::IntersectClip);
            const QColor accent = s.accentColor.isValid() ? s.accentColor : s.borderColor;
            QLinearGradient diag(panel.topLeft(), panel.bottomRight());
            diag.setColorAt(0, accent.darker(250));
            diag.setColorAt(.42, s.panelColor);
            diag.setColorAt(.8, s.panelColor.lighter(118));
            diag.setColorAt(1, s.barFillColor.darker(350));
            p.fillRect(panel, diag);
            p.setPen(QPen(QColor(195, 220, 255, 15), k));
            const double w = panel.width();
            for (int i = 0; i < 18; ++i) {
                const auto pt = panel.topRight() - QPointF(w * i * .023, 0);
                p.drawLine(pt, pt + QPointF(.37 * w, .37 * w));
            }
            const double h = panel.height();
            for (int i = 0; i < 2; ++i) {
                const QColor color = i ? s.barFillColor : accent;
                const auto pt = i ? panel.bottomRight() : panel.topLeft();
                const double sign = i ? -1 : 1;
                p.setPen(QPen(color, 4 * k));
                p.drawLine(pt + QPointF(sign * radius, sign * 4 * k),
                           pt + QPointF(sign * .30 * w, sign * 4 * k));
                p.drawLine(pt + QPointF(sign * 4 * k, sign * radius),
                           pt + QPointF(sign * 4 * k, sign * .24 * h));
                p.setPen(QPen(color, 1.5 * k));
                for (int j = 0; j < 8; ++j) {
                    const auto a = pt + QPointF(sign * (.34 + .014 * j) * w, sign * 4 * k);
                    p.drawLine(a, a + QPointF(-sign * 3 * k, sign * 5 * k));
                }
            }
            p.restore();
        }
        if (s.panelEffect == "metal") {
            // Accent light rising from the lower left and a fainter one top right.
            const QColor accent = s.accentColor.isValid() ? s.accentColor : s.borderColor;
            p.save();
            QPainterPath clip;
            clip.addRoundedRect(panel, radius, radius);
            p.setClipPath(clip);
            const double reach = qMax(panel.width(), panel.height());
            auto light = [&](const QPointF &at, double size, int alpha) {
                QRadialGradient g(at, size);
                QColor c = accent;
                c.setAlpha(alpha);
                g.setColorAt(0, c);
                c.setAlpha(alpha / 3);
                g.setColorAt(0.45, c);
                c.setAlpha(0);
                g.setColorAt(1, c);
                p.setBrush(g);
                p.drawRect(panel);
            };
            light(QPointF(panel.left() + panel.width() * 0.1, panel.bottom()), reach * 0.7, 80);
            light(QPointF(panel.right(), panel.top()), reach * 0.45, 40);
            p.restore();
        }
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
    if (s.borderWidth > 0 && s.panelEffect == "metal") {
        // Brushed metal: light at the top and bottom edges, dark between,
        // with a dark hairline inside.
        const double half = s.borderWidth * k / 2.0;
        const QRectF edge = panel.adjusted(half, half, -half, -half);
        QLinearGradient metal(panel.topLeft(), panel.bottomLeft());
        metal.setColorAt(0, s.borderColor.lighter(115));
        metal.setColorAt(0.18, s.borderColor.darker(190));
        metal.setColorAt(0.5, s.borderColor.darker(120));
        metal.setColorAt(0.82, s.borderColor.darker(210));
        metal.setColorAt(1, s.borderColor);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QBrush(metal), s.borderWidth * k));
        p.drawRoundedRect(edge, radius, radius);
        p.setPen(QPen(QColor(0, 0, 0, 150), 1.0 * k));
        const double in = s.borderWidth * k + 0.5 * k;
        p.drawRoundedRect(panel.adjusted(in, in, -in, -in), qMax(0.0, radius - in),
                          qMax(0.0, radius - in));
    } else if (s.borderWidth > 0) {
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
            if (s.titleBox) {
                if (s.panelEffect == "clean" || s.panelEffect == "cinema")
                    p.fillRect(QRectF(titleRect.left(), titleRect.bottom() - 2*k, titleRect.width(), 2*k),
                               s.borderColor);
                else
                    drawBox(p, titleRect, s.panelEffect == "circuit" ? "square" : "rounded",
                            s.titleBoxColor, s.borderColor, 2.0, k);
            }
            drawText(p, titleRect, s.titleStyle, s.title, kTitlePx * l.headerH / kHeaderH, k,
                     seconds, look.chars);
        }
        p.restore();
    }

    if (s.kind == "versus" || s.kind == "verdict" || s.kind == "match" || s.kind == "guest") {
        if (s.kind == "versus")
            paintVersus(p, s, l, seconds);
        else if (s.kind == "verdict")
            paintVerdict(p, s, l, seconds);
        else if (s.kind == "match")
            paintMatch(p, s, l, seconds);
        else
            paintGuest(p, s, l, seconds);
        p.restore();
        return;
    }

    // Rows
    const double iconX = l.pad;
    const double barX = l.pad + (l.iconS > 0 ? l.iconS + 18 : 0);
    const double rowPx = kLabelPx * l.barH / kBarH;
    // Before/After: the signed difference sits between the bar and the badge.
    const bool deltas = s.showChange && l.badges && !s.hiddenValues;
    const double deltaW = deltas ? rowPx * (0.6 * (s.valueMax < 20 ? 4 : 4) + 0.6)
                                       * s.valueStyle.size / 100.0
                                 : 0.0;
    const double badgeRoom = l.badges ? l.badgeS + 18 + deltaW : 0;
    const double barW = qMax(40.0, l.width - barX - badgeRoom - l.pad);
    for (int i = 0; i < s.rows.size(); ++i) {
        const Row &row = s.rows.at(i);
        const double y = l.rowsTop + i * (l.rowH + l.rowGap);
        const double begin = rowStart(s, i);
        // Before/After: a loss turns red for a moment before the bar retracts.
        const double hold = s.showChange && row.value < row.from ? kLossHoldSeconds : 0.0;
        const double t = s.fillSeconds > 0 ? (seconds - begin - hold) / s.fillSeconds : 1.0;
        const double progress = s.hiddenValues ? 0.0 : fillProgress(s, seconds - begin - hold);
        const double change = (row.value - row.from) / 100.0;
        const double fill = s.hiddenValues
                                ? 0.0
                                : qBound(0.0, row.from / 100.0 + change * progress, 1.0);
        // Bar widths per second, for waves that grow while the bar moves.
        const double velocity = (fillProgress(s, seconds - begin - hold + 0.02) - progress) / 0.02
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
        const bool separate = s.panelEffect == "prism" || s.panelEffect == "circuit"
                           || s.panelEffect == "clean" || s.panelEffect == "cinema" || s.panelEffect == "pop";
        const auto rowArea = unit(barX, y + (l.rowH - l.barH) / 2, barW, l.barH);
        auto bar = rowArea;
        if (separate) {
            const double yOffset = s.panelEffect == "clean" ? .9 : s.panelEffect == "cinema" ? .83 : .72;
            bar.setTop(rowArea.top() + rowArea.height() * yOffset);
        }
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
        BarChange barChange;
        if (s.showChange && !s.hiddenValues && row.from != row.value) {
            barChange.on = true;
            barChange.from = row.from / 100.0;
            barChange.target = row.value / 100.0;
            barChange.t = qMax(0.0, seconds - begin);
        }
        drawBar(p, s, bar, color, fill, velocity, t > 0.0 && t < 1.0, seconds, i, k, barChange);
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
            auto heading = rowArea;
            if (separate)
                heading.setHeight(rowArea.height() * .63);
            QRectF labelRect = heading;
            const double px = kLabelPx * l.barH / kBarH * (separate ? .9 : 1.);
            if (s.showValue) {
                const int characters = s.valuePrefix.size() + s.valueSuffix.size()
                                       + QString::number(s.valueMax).size()
                                       + (s.valueMax < 20 ? 2 : 0);
                const double valueW = px * (0.6 * characters + 0.4) * k * s.valueStyle.size / 100.0;
                labelRect.setRight(bar.right() - valueW);
                const QRectF valueRect(heading.right() - valueW - 4 * k, heading.top(), valueW, heading.height());
                const double value = qBound(0.0, row.from + (row.value - row.from) * progress, 100.0)
                                     * s.valueMax / 100.0;
                // Small scales (out of 10) show a decimal.
                QString number = s.valueMax < 20 ? QString::number(value, 'f', 1)
                                                 : QString::number(qRound(value));
                if (s.hiddenValues) {
                    // Each question mark lights up in turn, then glows softly.
                    number = s.valueMax < 20 ? QStringLiteral("?.?") : QStringLiteral("?");
                    const double lit = seconds - begin - s.fillSeconds * 0.5;
                    if (lit > 0) {
                        TextStyle glow = s.valueStyle;
                        glow.effect = QStringLiteral("glow");
                        glow.effectColor = s.accentColor.isValid() ? s.accentColor
                                                                   : s.valueStyle.color;
                        p.save();
                        p.setOpacity(p.opacity()
                                     * qMin(1.0, (0.55 + 0.45 * qExp(-lit * 2.5)) * lit * 6.0));
                        drawText(p, valueRect, glow, s.valuePrefix + number + s.valueSuffix, px, k,
                                 seconds);
                        p.restore();
                    }
                }
                drawText(p, valueRect, s.valueStyle, s.valuePrefix + number + s.valueSuffix, px,
                         k, seconds);
            }
            auto label = s.labelStyle;
            if (s.panelEffect == "circuit")
                label.upper = true;
            drawText(p, labelRect, label, row.label, px, k, seconds, labelLook.chars);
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
            if (deltas && badgeT > 0) {
                // +0.5 in the up color, -1.0 in the down color, 0.0 plain.
                const double delta = (row.value - row.from) * s.valueMax / 100.0;
                const bool small = s.valueMax < 20;
                const double shown = small ? qRound(delta * 10.0) / 10.0 : qRound(delta);
                QString text = small ? QString::number(qAbs(shown), 'f', 1)
                                     : QString::number(qAbs(int(shown)));
                TextStyle style = s.valueStyle;
                style.align = QStringLiteral("right");
                style.effect = QStringLiteral("none");
                if (shown > 0) {
                    text.prepend(QLatin1Char('+'));
                    style.color = s.upColor;
                } else if (shown < 0) {
                    text.prepend(QChar(0x2212));
                    style.color = s.downColor;
                } else {
                    style.color = s.borderColor;
                }
                const QRectF deltaRect = unit(l.width - l.pad - l.badgeS - 8 - deltaW, y,
                                              deltaW, l.rowH);
                p.save();
                const double in = qMin(1.0, badgeT / 0.25);
                p.setOpacity(p.opacity() * in);
                p.translate((1.0 - in) * -10 * k, 0);
                drawText(p, deltaRect, style, text, rowPx, k, seconds);
                p.restore();
            }
        }
    }
    if (s.panelShine && s.panelFill) {
        // One light pass across the panel once the bars are full.
        const double u = (seconds - panelShineStart(s)) / kPanelShineSeconds;
        if (u > 0.0 && u < 1.0) {
            const double e = u * u * (3.0 - 2.0 * u);
            const double band = panel.width() * 0.22;
            const double x = panel.left() - band * 2 + e * (panel.width() + band * 4);
            p.save();
            QPainterPath clip;
            clip.addRoundedRect(panel, radius, radius);
            p.setClipPath(clip);
            p.setPen(Qt::NoPen);
            // A slanted band: the gradient runs across it at 70 degrees.
            const QPointF center(x, panel.center().y());
            const QPointF axis(std::cos(qDegreesToRadians(20.0)), -std::sin(qDegreesToRadians(20.0)));
            QLinearGradient g(center - axis * band, center + axis * band);
            QColor light = s.accentColor.isValid() ? s.accentColor.lighter(170) : QColor(Qt::white);
            const double fade = qSin(M_PI * u);
            light.setAlpha(0);
            g.setColorAt(0, light);
            light.setAlpha(qBound(0, int(60 * fade), 255));
            g.setColorAt(0.4, light);
            g.setColorAt(0.5, QColor(255, 255, 255, qBound(0, int(100 * fade), 255)));
            g.setColorAt(0.6, light);
            light.setAlpha(0);
            g.setColorAt(1, light);
            p.setBrush(g);
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            p.drawRect(panel);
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

// Patti'studio: a failed write must never replace the last valid mask.
bool saveMask(const Card &settings, const QSize &frame, const QString &path)
{
    QSaveFile file(path);
    return !frame.isEmpty() && file.open(QIODevice::WriteOnly)
           && renderMask(settings, frame).save(&file, "PNG") && file.commit();
}

} // namespace StatCard
