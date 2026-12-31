// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: keep preset round trips testable without the timeline or a running MLT engine.
#include "gamingtemplates.h"

#include <cmath>

namespace GamingTemplates {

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
    return {{"look", look}, {"font", font},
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
    // Existing presets without a skin retain their original bare text.
    s.look = o.value("look").toString("classic");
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

} // namespace GamingTemplates
