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

#include "gamingtemplates.h"
#include "gamingtemplatebuilder.h"

#include "docks/timelinedock.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "shotcut_mlt_properties.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QUndoStack>

#include <algorithm>
#include <cmath>

namespace GamingTemplates {

static QString tr(const char *text)
{
    return QCoreApplication::translate("GamingTemplates", text);
}

QJsonObject Player::toJson() const
{
    return {{"video", video},
            {"start", start},
            {"end", end},
            {"name", name},
            {"detail", detail},
            {"picture", picture},
            {"icon", icon},
            {"color", color.name(QColor::HexArgb)},
            {"cropLeft", cropLeft},
            {"cropRight", cropRight},
            {"cropTop", cropTop},
            {"cropBottom", cropBottom},
            {"zoom", zoom},
            {"offsetX", offsetX},
            {"offsetY", offsetY},
            {"showName", showName},
            {"showDetail", showDetail},
            {"showTimer", showTimer}};
}

Player Player::fromJson(const QJsonObject &o)
{
    Player p;
    p.video = o.value("video").toString();
    p.start = o.value("start").toDouble();
    p.end = o.value("end").toDouble();
    p.name = o.value("name").toString();
    p.detail = o.value("detail").toString();
    p.picture = o.value("picture").toString();
    p.icon = o.value("icon").toString();
    if (o.contains("color"))
        p.color = QColor(o.value("color").toString());
    p.cropLeft = o.value("cropLeft").toDouble();
    p.cropRight = o.value("cropRight").toDouble();
    p.cropTop = o.value("cropTop").toDouble();
    p.cropBottom = o.value("cropBottom").toDouble();
    p.zoom = o.value("zoom").toDouble(1);
    p.offsetX = o.value("offsetX").toDouble();
    p.offsetY = o.value("offsetY").toDouble();
    p.showName = o.value("showName").toBool(true);
    p.showDetail = o.value("showDetail").toBool(true);
    p.showTimer = o.value("showTimer").toBool(true);
    return p;
}

QJsonObject Style::toJson() const
{
    return {{"font", font},
            {"nameSize", nameSize},
            {"detailSize", detailSize},
            {"timerSize", timerSize},
            {"textPosition", textPosition},
            {"background", background.name(QColor::HexArgb)},
            {"divider", divider.name(QColor::HexArgb)},
            {"dividerWidth", dividerWidth}};
}

Style Style::fromJson(const QJsonObject &o)
{
    Style s;
    s.font = o.value("font").toString(s.font);
    s.nameSize = o.value("nameSize").toInt(s.nameSize);
    s.detailSize = o.value("detailSize").toInt(s.detailSize);
    s.timerSize = o.value("timerSize").toInt(s.timerSize);
    s.textPosition = o.value("textPosition").toString(s.textPosition);
    if (o.contains("background"))
        s.background = QColor(o.value("background").toString());
    if (o.contains("divider"))
        s.divider = QColor(o.value("divider").toString());
    s.dividerWidth = o.value("dividerWidth").toInt(s.dividerWidth);
    return s;
}

int HeadToHead::autoWinner() const
{
    if (a.raceSeconds() <= 0 && b.raceSeconds() <= 0)
        return -1;
    if (std::abs(a.raceSeconds() - b.raceSeconds()) < 0.005)
        return -1; // a tie
    return a.raceSeconds() < b.raceSeconds() ? 0 : 1;
}

QJsonObject HeadToHead::toJson() const
{
    return {{"a", a.toJson()},
            {"b", b.toJson()},
            {"style", style.toJson()},
            {"layout", layout},
            {"finished", finished},
            {"finishedText", finishedText},
            {"results", results},
            {"resultsSeconds", resultsSeconds},
            {"fadeSeconds", fadeSeconds},
            {"winner", winner},
            {"resultsTitle", resultsTitle}};
}

HeadToHead HeadToHead::fromJson(const QJsonObject &o)
{
    HeadToHead h;
    h.a = Player::fromJson(o.value("a").toObject());
    h.b = Player::fromJson(o.value("b").toObject());
    h.style = Style::fromJson(o.value("style").toObject());
    h.layout = o.value("layout").toString(h.layout);
    h.finished = o.value("finished").toString(h.finished);
    h.finishedText = o.value("finishedText").toString(h.finishedText);
    h.results = o.value("results").toBool(true);
    h.resultsSeconds = o.value("resultsSeconds").toDouble(h.resultsSeconds);
    h.fadeSeconds = o.value("fadeSeconds").toDouble(h.fadeSeconds);
    h.winner = o.value("winner").toInt(-1);
    h.resultsTitle = o.value("resultsTitle").toString(h.resultsTitle);
    return h;
}

QString formatTime(double seconds)
{
    seconds = std::max(0.0, seconds);
    const qint64 hundredths = qRound64(seconds * 100);
    const qint64 minutes = hundredths / 6000;
    const double rest = (hundredths % 6000) / 100.0;
    return QStringLiteral("%1:%2").arg(minutes, 2, 10, QLatin1Char('0')).arg(rest, 5, 'f', 2, QLatin1Char('0'));
}

QString formatDifference(double seconds)
{
    return QStringLiteral("+%1 s").arg(std::abs(seconds), 0, 'f', 2);
}

QString build(const HeadToHead &h)
{
    using namespace Builder;
    const Player *players[2] = {&h.a, &h.b};
    for (int i = 0; i < 2; ++i) {
        if (players[i]->video.isEmpty() || !QFileInfo::exists(players[i]->video))
            return tr("Choose a gameplay video for player %1.").arg(i ? "B" : "A");
        if (players[i]->raceSeconds() <= 0)
            return tr("The end point of player %1 must be after its start point.").arg(i ? "B" : "A");
    }
    const double fps = MLT.profile().fps();
    const int race = qRound(h.raceSeconds() * fps) + 1; // the last frame shows the final time
    const bool stacked = h.layout == QLatin1String("stacked");
    const QRectF halves[2] = {stacked ? QRectF(0, 0, 1, 0.5) : QRectF(0, 0, 0.5, 1),
                              stacked ? QRectF(0, 0.5, 1, 0.5) : QRectF(0.5, 0, 0.5, 1)};
    QList<Layer> layers;

    // Background behind the letterboxed halves.
    layers << Layer{tr("H2H Background"), colorClip(h.style.background, race), 0};

    for (int i = 0; i < 2; ++i) {
        const Player &p = *players[i];
        const QString who = p.name.isEmpty() ? (i ? QStringLiteral("B") : QStringLiteral("A")) : p.name;
        const QRectF rect = framing(halves[i], p.zoom, p.offsetX, p.offsetY);
        const int own = qRound(p.raceSeconds() * fps) + 1;
        const int startFrame = qRound(p.start * fps);
        QString xml = videoClip(p.video, startFrame, std::min(own, race), rect, p.cropLeft, p.cropRight,
                                p.cropTop, p.cropBottom);
        if (xml.isEmpty())
            return tr("Could not open %1.").arg(QFileInfo(p.video).fileName());
        layers << Layer{tr("H2H %1 video").arg(who), xml, 0};
        if (own < race) {
            // Finished first: hold the finishing frame for the rest of the race.
            const QString hold = freezeClip(p.video, startFrame + own - 1, race - own, rect, p.cropLeft,
                                            p.cropRight, p.cropTop, p.cropBottom, h.finished,
                                            h.finishedText, h.style.font, p.color);
            if (!hold.isEmpty())
                layers << Layer{tr("H2H %1 finished").arg(who), hold, own};
        }
        // Name, character / class and the timer, each its own text filter.
        Texts texts;
        const bool top = h.style.textPosition != QLatin1String("bottom");
        const QRectF area = halves[i].adjusted(0.02 * halves[i].width(), 0.03, -0.02 * halves[i].width(), -0.03);
        const QString valign = top ? "top" : "bottom";
        const QString halign = (!stacked && i == 1) ? "right" : "left";
        if (p.showName && !p.name.isEmpty())
            texts << Text{p.name, area, h.style.font, h.style.nameSize, 800, p.color, halign, valign,
                          top ? 0.0 : -(h.style.detailSize + 8) / 1080.0};
        if (p.showDetail && !p.detail.isEmpty())
            texts << Text{p.detail, area, h.style.font, h.style.detailSize, 500, QColor(235, 235, 240), halign,
                          valign, top ? (h.style.nameSize + 8) / 1080.0 : 0.0};
        TimerText timer;
        timer.show = p.showTimer;
        timer.area = area;
        timer.font = h.style.font;
        timer.size = h.style.timerSize;
        timer.seconds = p.raceSeconds();
        timer.halign = halign;
        timer.valign = top ? "bottom" : "top";
        layers << Layer{tr("H2H %1 info").arg(who), infoClip(race, texts, timer), 0};
        if (!p.picture.isEmpty() && QFileInfo::exists(p.picture)) {
            const double size = 0.16;
            const QRectF pic(halign == "right" ? area.right() - size * 0.5625 : area.left(),
                             top ? area.top() + (h.style.nameSize + h.style.detailSize + 24) / 1080.0
                                 : area.bottom() - size - (h.style.nameSize + h.style.detailSize + 24) / 1080.0,
                             size * 0.5625, size);
            layers << Layer{tr("H2H %1 picture").arg(who), stillClip(p.picture, race, pic), 0};
        }
        if (!p.icon.isEmpty() && QFileInfo::exists(p.icon)) {
            const double size = 0.07;
            const QRectF ico(halign == "right" ? area.right() - size * 0.5625 - 0.2 * area.width() : area.left() + 0.2 * area.width(),
                             top ? area.top() : area.bottom() - size, size * 0.5625, size);
            layers << Layer{tr("H2H %1 class icon").arg(who), stillClip(p.icon, race, ico), 0};
        }
    }
    if (h.style.dividerWidth > 0) {
        const double w = h.style.dividerWidth / (stacked ? 1080.0 : 1920.0);
        const QRectF line = stacked ? QRectF(0, 0.5 - w / 2, 1, w) : QRectF(0.5 - w / 2, 0, w, 1);
        layers << Layer{tr("H2H Divider"), colorClip(h.style.divider, race, line), 0};
    }

    if (h.results) {
        const int winner = h.winner >= 0 ? h.winner : h.autoWinner();
        const double ta = h.a.raceSeconds(), tb = h.b.raceSeconds();
        const QString nameA = h.a.name.isEmpty() ? tr("Player A") : h.a.name;
        const QString nameB = h.b.name.isEmpty() ? tr("Player B") : h.b.name;
        Texts lines;
        const QColor white(240, 240, 244);
        lines << Text{h.resultsTitle, QRectF(0.1, 0.12, 0.8, 0.12), h.style.font, 96, 900, h.style.divider, "center", "middle"};
        lines << Text{nameA + "   " + formatTime(ta), QRectF(0.1, 0.34, 0.8, 0.1), h.style.font, 72, 700, h.a.color, "center", "middle"};
        lines << Text{nameB + "   " + formatTime(tb), QRectF(0.1, 0.46, 0.8, 0.1), h.style.font, 72, 700, h.b.color, "center", "middle"};
        lines << Text{tr("Difference %1").arg(formatDifference(ta - tb)), QRectF(0.1, 0.6, 0.8, 0.08), h.style.font, 52, 500, white, "center", "middle"};
        const QString win = winner < 0 ? tr("TIE") : tr("WINNER: %1").arg(winner == 0 ? nameA : nameB);
        lines << Text{win, QRectF(0.1, 0.72, 0.8, 0.12), h.style.font, 88, 900,
                      winner == 1 ? h.b.color : (winner == 0 ? h.a.color : white), "center", "middle"};
        const int frames = qMax(1, qRound(h.resultsSeconds * fps));
        QColor card = h.style.background;
        card.setAlpha(235);
        layers << Layer{tr("H2H Results"), resultsClip(card, frames, lines, qRound(h.fadeSeconds * fps)), race};
        const QString *pictures[2] = {&h.a.picture, &h.b.picture};
        for (int i = 0; i < 2; ++i) {
            if (pictures[i]->isEmpty() || !QFileInfo::exists(*pictures[i]))
                continue;
            const QRectF pic(i == 0 ? 0.03 : 0.97 - 0.18, 0.3, 0.18, 0.4);
            layers << Layer{tr("H2H Results picture"), stillClip(*pictures[i], frames, pic, qRound(h.fadeSeconds * fps)), race};
        }
    }
    return place(tr("Add Head to Head"), layers);
}

static const char *kGroup = "gamingToolkit";

HeadToHead lastHeadToHead()
{
    QSettings s;
    const auto doc = QJsonDocument::fromJson(s.value(QStringLiteral("%1/h2h/last").arg(kGroup)).toByteArray());
    return doc.isObject() ? HeadToHead::fromJson(doc.object()) : HeadToHead();
}

void saveLastHeadToHead(const HeadToHead &h)
{
    QSettings().setValue(QStringLiteral("%1/h2h/last").arg(kGroup),
                         QJsonDocument(h.toJson()).toJson(QJsonDocument::Compact));
}

QStringList presetNames(const QString &kind)
{
    QSettings s;
    s.beginGroup(QStringLiteral("%1/%2/presets").arg(kGroup, kind));
    auto names = s.childKeys();
    names.sort(Qt::CaseInsensitive);
    return names;
}

QJsonObject loadPreset(const QString &kind, const QString &name)
{
    QSettings s;
    const auto doc = QJsonDocument::fromJson(
        s.value(QStringLiteral("%1/%2/presets/%3").arg(kGroup, kind, name)).toByteArray());
    return doc.object();
}

void savePreset(const QString &kind, const QString &name, const QJsonObject &o)
{
    QSettings().setValue(QStringLiteral("%1/%2/presets/%3").arg(kGroup, kind, name),
                         QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void removePreset(const QString &kind, const QString &name)
{
    QSettings().remove(QStringLiteral("%1/%2/presets/%3").arg(kGroup, kind, name));
}

} // namespace GamingTemplates
