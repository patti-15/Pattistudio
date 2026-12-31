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

#include "gamingtemplatebuilder.h"

#include "docks/timelinedock.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "shotcut_mlt_properties.h"

#include <QCoreApplication>
#include <QStringList>
#include <QUndoStack>
#include <QUuid>

#include <algorithm>
#include <memory>

namespace GamingTemplates::Builder {

namespace {

double W()
{
    return MLT.profile().width();
}

double H()
{
    return MLT.profile().height();
}

QByteArray pixelRect(const QRectF &r)
{
    return QStringLiteral("%1 %2 %3 %4 1")
        .arg(r.x() * W(), 0, 'f', 1)
        .arg(r.y() * H(), 0, 'f', 1)
        .arg(r.width() * W(), 0, 'f', 1)
        .arg(r.height() * H(), 0, 'f', 1)
        .toUtf8();
}

QByteArray colorText(const QColor &c)
{
    return c.name(QColor::HexArgb).toUtf8();
}

void hash(Mlt::Filter &f)
{
    f.set(kShotcutHashProperty, QUuid::createUuid().toByteArray().constData());
}

// Size, Position & Rotate in Fit mode: never stretches the picture.
void attachAffine(Mlt::Producer &p, const QRectF &rect, int frames, bool upscale = false)
{
    Mlt::Filter f(MLT.profile(), "affine");
    if (!f.is_valid())
        return;
    f.set(kShotcutFilterProperty, "affineSizePosition");
    f.set("background", "color:#00000000");
    // Patti'studio: let small race videos reach the fit bounds without stretching.
    f.set("transition.fill", upscale ? 1 : 0);
    f.set("transition.distort", 0);
    f.set("transition.valign", "middle");
    f.set("transition.halign", "center");
    f.set("transition.threads", 0);
    f.set("transition.fix_rotate_x", 0);
    f.set("transition.rect", pixelRect(rect).constData());
    f.set_in_and_out(p.get_in(), p.get_in() + frames - 1);
    hash(f);
    p.attach(f);
}

void attachCrop(Mlt::Producer &p, double left, double right, double top, double bottom, int frames)
{
    if (left <= 0 && right <= 0 && top <= 0 && bottom <= 0)
        return;
    Mlt::Filter f(MLT.profile(), "crop");
    if (!f.is_valid())
        return;
    f.set(kShotcutFilterProperty, "crop");
    f.set("use_profile", 1);
    f.set("center", 0);
    f.set("center_bias", 0);
    f.set("left", qRound(left / 100.0 * W()));
    f.set("right", qRound(right / 100.0 * W()));
    f.set("top", qRound(top / 100.0 * H()));
    f.set("bottom", qRound(bottom / 100.0 * H()));
    f.set_in_and_out(p.get_in(), p.get_in() + frames - 1);
    hash(f);
    p.attach(f);
}

void textProps(Mlt::Filter &f, const QString &font, int size, int weight, const QColor &color,
               const QString &halign, const QString &valign, const QRectF &area)
{
    f.set("family", font.toUtf8().constData());
    f.set("size", qRound(size * H() / 1080.0));
    f.set("shotcut:usePointSize", 1);
    f.set("shotcut:pointSize", std::max(1, qRound(size * H() / 1080.0 * 0.75)));
    f.set("weight", weight);
    f.set("style", "normal");
    f.set("fgcolour", colorText(color).constData());
    f.set("bgcolour", "#00000000");
    f.set("olcolour", "#cc000000");
    f.set("outline", 3);
    f.set("pad", 0);
    f.set("opacity", 1.0);
    f.set("halign", halign.toUtf8().constData());
    f.set("valign", valign.toUtf8().constData());
    f.set("geometry", pixelRect(area).constData());
}

void attachText(Mlt::Producer &p, const Text &t, int frames)
{
    Mlt::Filter f(MLT.profile(), "dynamictext");
    if (!f.is_valid())
        return;
    f.set(kShotcutFilterProperty, "dynamicText");
    f.set("argument", t.text.toUtf8().constData());
    textProps(f, t.font, t.size, t.weight, t.color, t.halign, t.valign, t.area.translated(0, t.dy));
    f.set_in_and_out(p.get_in(), p.get_in() + frames - 1);
    hash(f);
    p.attach(f);
}

void attachFadeIn(Mlt::Producer &p, int frames, int fade)
{
    if (fade <= 0)
        return;
    fade = std::min(fade, frames);
    Mlt::Filter f(MLT.profile(), "brightness");
    if (!f.is_valid())
        return;
    f.set(kShotcutFilterProperty, "fadeInBrightness");
    f.set("level", 1);
    f.set("alpha", QStringLiteral("0=0;%1=1").arg(std::max(1, fade - 1)).toUtf8().constData());
    f.set(kShotcutAnimInProperty, p.frames_to_time(fade, mlt_time_clock));
    f.set_in_and_out(p.get_in(), p.get_in() + frames - 1);
    hash(f);
    p.attach(f);
}

QString motionRect(double dx, double dy, double zoom, double opacity)
{
    const double w = W() * zoom, h = H() * zoom;
    return QStringLiteral("%1 %2 %3 %4 %5")
        .arg((W() - w) / 2 + dx * W(), 0, 'f', 1)
        .arg((H() - h) / 2 + dy * H(), 0, 'f', 1)
        .arg(w, 0, 'f', 1)
        .arg(h, 0, 'f', 1)
        .arg(opacity, 0, 'f', 3);
}

QString motionStart(const QString &type)
{
    if (type == QLatin1String("slide"))
        return motionRect(0, 0.08, 1, 0);
    if (type == QLatin1String("zoom"))
        return motionRect(0, 0, 0.85, 0);
    return motionRect(0, 0, 1, 0); // fade
}

void attachMotion(Mlt::Producer &p, int frames, const Motion &m)
{
    const bool in = m.in != QLatin1String("none") && m.inFrames > 0;
    const bool out = m.out != QLatin1String("none") && m.outFrames > 0;
    if (!in && !out)
        return;
    const int inFrames = std::min(m.inFrames, frames / 2);
    const int outFrames = std::min(m.outFrames, frames - inFrames);
    QStringList keys;
    const QString still = motionRect(0, 0, 1, 1);
    if (in) {
        keys << QStringLiteral("0~=%1").arg(motionStart(m.in));
        keys << QStringLiteral("%1=%2").arg(inFrames).arg(still);
    } else {
        keys << QStringLiteral("0=%1").arg(still);
    }
    if (out) {
        keys << QStringLiteral("%1~=%2").arg(frames - 1 - outFrames).arg(still);
        keys << QStringLiteral("%1=%2").arg(frames - 1).arg(motionStart(m.out));
    }
    Mlt::Filter f(MLT.profile(), "qtblend");
    if (!f.is_valid())
        return;
    f.set(kShotcutFilterProperty, "pattistudioMotionKeys");
    f.set("rect", keys.join(';').toUtf8().constData());
    f.set("compositing", 0);
    f.set("distort", 0);
    f.set_in_and_out(p.get_in(), p.get_in() + frames - 1);
    hash(f);
    p.attach(f);
}

Mlt::Producer *transparent(int frames)
{
    auto p = new Mlt::Producer(MLT.profile(), "color", "#00000000");
    p->set("length", frames);
    p->set_in_and_out(0, frames - 1);
    p->set("mlt_image_format", "rgba");
    return p;
}

} // namespace

QRectF framing(const QRectF &cell, double zoom, double offsetX, double offsetY)
{
    zoom = std::max(0.05, zoom);
    const QSizeF size(cell.width() * zoom, cell.height() * zoom);
    const QPointF centre = cell.center() + QPointF(offsetX * cell.width(), offsetY * cell.height());
    return QRectF(centre - QPointF(size.width() / 2, size.height() / 2), size);
}

QString colorClip(const QColor &color, int frames, const QRectF &rect)
{
    Mlt::Producer p(MLT.profile(), "color", colorText(color).constData());
    if (!p.is_valid())
        return {};
    p.set("length", frames);
    p.set_in_and_out(0, frames - 1);
    p.set("mlt_image_format", "rgba");
    if (rect != QRectF(0, 0, 1, 1)) {
        // A bar: the colour scaled into the rectangle (Distort keeps it a bar).
        Mlt::Filter f(MLT.profile(), "affine");
        f.set(kShotcutFilterProperty, "affineSizePosition");
        f.set("background", "color:#00000000");
        f.set("transition.fill", 1);
        f.set("transition.distort", 1);
        f.set("transition.threads", 0);
        f.set("transition.rect", pixelRect(rect).constData());
        f.set_in_and_out(0, frames - 1);
        hash(f);
        p.attach(f);
    }
    return MLT.XML(&p);
}

QString videoClip(const QString &path, int in, int frames, const QRectF &rect, double cropLeft,
                  double cropRight, double cropTop, double cropBottom)
{
    std::unique_ptr<Mlt::Producer> opened(new Mlt::Producer(MLT.profile(), path.toUtf8().constData()));
    if (!opened->is_valid())
        return {};
    std::unique_ptr<Mlt::Producer> p(MLT.setupNewProducer(opened.get()));
    if (!p || !p->is_valid())
        return {};
    p->set_in_and_out(std::max(0, in), std::max(0, in) + frames - 1);
    attachCrop(*p, cropLeft, cropRight, cropTop, cropBottom, frames);
    attachAffine(*p, rect, frames, true);
    return MLT.XML(p.get());
}

QString freezeClip(const QString &path, int frame, int frames, const QRectF &rect, double cropLeft,
                   double cropRight, double cropTop, double cropBottom, const QString &look,
                   const QString &label, const QString &font, const QColor &labelColor)
{
    std::unique_ptr<Mlt::Producer> opened(new Mlt::Producer(MLT.profile(), path.toUtf8().constData()));
    if (!opened->is_valid())
        return {};
    std::unique_ptr<Mlt::Producer> made(MLT.setupNewProducer(opened.get()));
    if (!made || made->type() != mlt_service_chain_type)
        return {};
    Mlt::Chain chain(*made);
    frame = std::max(0, frame);
    chain.set("length", chain.frames_to_time(qRound(MLT.profile().fps() * 3600 * 4), mlt_time_clock));
    chain.set_in_and_out(frame, frame + frames - 1);
    // The same timeremap link Freeze Frame uses, so the hold stays frozen
    // when the clip is made longer (TimelineDock::isFreezeClip).
    Mlt::Link link("timeremap");
    link.set_profile(MLT.profile());
    link.set(kShotcutFilterProperty, "speedForward");
    link.set_in_and_out(frame, frame + frames - 1);
    link.anim_set("speed_map", 0, 0, 0, mlt_keyframe_discrete);
    link.set("pattistudio:freeze", 1);
    chain.attach(link);
    int normalizers = 0;
    for (int i = 0; i < chain.link_count(); i++) {
        std::unique_ptr<Mlt::Link> l(chain.link(i));
        if (l->is_valid() && l->get_int("_loader"))
            normalizers++;
        else
            break;
    }
    chain.move_link(chain.link_count() - 1, normalizers);
    attachCrop(chain, cropLeft, cropRight, cropTop, cropBottom, frames);
    if (look == QLatin1String("dim") || look == QLatin1String("gray")) {
        if (look == QLatin1String("gray")) {
            Mlt::Filter gray(MLT.profile(), "frei0r.saturat0r");
            if (gray.is_valid()) {
                gray.set("0", 0.0);
                gray.set_in_and_out(frame, frame + frames - 1);
                hash(gray);
                chain.Service::attach(gray);
            }
        }
        Mlt::Filter dim(MLT.profile(), "brightness");
        if (dim.is_valid()) {
            dim.set(kShotcutFilterProperty, "brightness");
            dim.set("level", 0.55);
            dim.set_in_and_out(frame, frame + frames - 1);
            hash(dim);
            chain.Service::attach(dim);
        }
    }
    attachAffine(chain, rect, frames, true);
    if (!label.isEmpty()) {
        Text t{label, rect, font, 72, 900, labelColor, "center", "middle"};
        Mlt::Filter f(MLT.profile(), "dynamictext");
        if (f.is_valid()) {
            f.set(kShotcutFilterProperty, "dynamicText");
            f.set("argument", t.text.toUtf8().constData());
            textProps(f, t.font, t.size, t.weight, t.color, t.halign, t.valign, t.area);
            f.set_in_and_out(frame, frame + frames - 1);
            hash(f);
            chain.Service::attach(f);
        }
    }
    return MLT.XML(&chain);
}

// Patti'studio: scale about the subtitle baseline area, not the frame centre.
QString captionClip(const QString &text, int frames, int size, const QColor &color, bool slide)
{
    std::unique_ptr<Mlt::Producer> p(transparent(frames));
    Mlt::Filter title(MLT.profile(), "dynamictext");
    Mlt::Filter motion(MLT.profile(), "qtblend");
    if (!p->is_valid() || !title.is_valid() || !motion.is_valid())
        return {};
    p->set(kShotcutCaptionProperty, text.toUtf8().constData());
    title.set(kShotcutFilterProperty, "dynamicText");
    title.set("argument", text.toUtf8().constData());
    textProps(title, "Impact", size, 800, color, "center", "middle", QRectF(.075, .65, .85, .26));
    title.set("outline", std::max(2, qRound(size * H() / 12000.0)));
    title.set("olcolour", "#ff080810");
    title.set_in_and_out(0, frames - 1);
    hash(title);
    p->attach(title);
    const int settle = std::clamp(qRound(.15 * MLT.profile().fps()), 2, frames - 1);
    QStringList keys;
    keys << "0~=" + (slide ? motionRect(0, .09, 1, 0) : motionRect(0, .084, .70, .65));
    if (!slide)
        keys << QString::number(settle / 2) + "~=" + motionRect(0, -.028, 1.10, 1);
    keys << QString::number(settle) + "=" + motionRect(0, 0, 1, 1);
    motion.set(kShotcutFilterProperty, "pattistudioMotionKeys");
    motion.set("rect", keys.join(';').toUtf8().constData());
    motion.set("compositing", 0);
    motion.set("distort", 0);
    motion.set_in_and_out(0, frames - 1);
    hash(motion);
    p->attach(motion);
    return MLT.XML(p.get());
}

// Patti'studio: vector plates share the text producer, so editing either run
// does not add extra tracks or external artwork to a project.
static void duelLayer(Mlt::Producer &p, int frames, const QRectF &rect, QColor accent,
                      bool right, const QString &look, QColor opponent = {}, QColor winner = {})
{
    if (look == "classic")
        return;
    Mlt::Filter f(MLT.profile(), "pattistudio_card");
    if (!f.is_valid())
        return;
    f.set("patti_duel", opponent.isValid() ? 2 : 1);
    f.set("patti_look", look.toUtf8().constData());
    f.set("patti_right", int(right));
    f.set(kShotcutHiddenProperty, 1);
    f.set("rect", QStringLiteral("%1 %2 %3 %4").arg(rect.x()).arg(rect.y())
                      .arg(rect.width()).arg(rect.height()).toUtf8().constData());
    f.set("color", colorText(accent).constData());
    if (opponent.isValid()) {
        f.set("border_color", colorText(opponent).constData());
        f.set("header_color", colorText(winner).constData());
    }
    f.set_in_and_out(0, frames - 1);
    hash(f);
    p.attach(f);
}

QString infoClip(int frames, const Texts &texts, const TimerText &timer)
{
    std::unique_ptr<Mlt::Producer> p(transparent(frames));
    const bool right = timer.halign == "right";
    const auto area = timer.area;
    auto plate = [&](double width, double height, bool bottom) {
        const double pad = .012;
        const double w = qMin(area.width(), width);
        const double h = qMin(area.height() * .49, height);
        duelLayer(*p, frames, QRectF(right ? area.right() - w + pad : area.left() - pad,
                                    bottom ? area.bottom() - h + pad : area.top() - pad, w, h),
                  timer.accent, right, timer.look);
    };
    if (!texts.isEmpty()) {
        double height = .03;
        for (const auto &t : texts)
            height += t.size * 1.25 / 1080.;
        plate(.355, height, timer.valign == "top");
    }
    if (timer.show)
        plate(.055 + timer.size * 4.8 / 1920., .035 + timer.size * 1.2 / 1080., timer.valign == "bottom");
    for (const auto &t : texts)
        attachText(*p, t, frames);
    if (timer.show) {
        Mlt::Filter f(MLT.profile(), "timer");
        if (f.is_valid()) {
            f.set(kShotcutFilterProperty, "timer");
            f.set("format", "MM:SS.SS");
            f.set("start", "00:00:00.000");
            f.set("duration", p->frames_to_time(qRound(timer.seconds * MLT.profile().fps()), mlt_time_clock));
            f.set("offset", "00:00:00.000");
            f.set("speed", 1.0);
            f.set("direction", "up");
            textProps(f, timer.font, timer.size, 800, QColor(255, 255, 255), timer.halign, timer.valign,
                      timer.area);
            f.set("bgcolour", timer.look == "classic" ? "#99000000" : "#00000000");
            f.set("pad", qRound(10 * H() / 1080.0));
            f.set_in_and_out(0, frames - 1);
            hash(f);
            p->attach(f);
        }
    }
    return MLT.XML(p.get());
}

QString stillClip(const QString &path, int frames, const QRectF &rect, int fadeFrames, const Motion &motion)
{
    std::unique_ptr<Mlt::Producer> opened(new Mlt::Producer(MLT.profile(), path.toUtf8().constData()));
    if (!opened->is_valid())
        return {};
    std::unique_ptr<Mlt::Producer> p(MLT.setupNewProducer(opened.get()));
    p->set("length", frames);
    p->set_in_and_out(0, frames - 1);
    attachAffine(*p, rect, frames);
    attachFadeIn(*p, frames, fadeFrames);
    attachMotion(*p, frames, motion);
    return MLT.XML(p.get());
}

QString mediaClip(const QString &path, bool video, int in, int frames, const QRectF &rect, double cropLeft,
                  double cropRight, double cropTop, double cropBottom, const Motion &motion)
{
    std::unique_ptr<Mlt::Producer> opened(new Mlt::Producer(MLT.profile(), path.toUtf8().constData()));
    if (!opened->is_valid())
        return {};
    std::unique_ptr<Mlt::Producer> p(MLT.setupNewProducer(opened.get()));
    if (!p || !p->is_valid())
        return {};
    if (video) {
        in = std::max(0, in);
        p->set_in_and_out(in, in + frames - 1);
    } else {
        p->set("length", frames);
        p->set_in_and_out(0, frames - 1);
    }
    attachCrop(*p, cropLeft, cropRight, cropTop, cropBottom, frames);
    attachAffine(*p, rect, frames);
    attachMotion(*p, frames, motion);
    return MLT.XML(p.get());
}

QString cardClip(const Card &card, int frames, const Texts &texts, const Motion &motion)
{
    std::unique_ptr<Mlt::Producer> p(transparent(frames));
    Mlt::Filter f(MLT.profile(), "pattistudio_card");
    if (!f.is_valid())
        return {};
    f.set(kShotcutFilterProperty, "pattistudioCard");
    f.set("rect", QStringLiteral("%1 %2 %3 %4")
                      .arg(card.rect.x(), 0, 'f', 4)
                      .arg(card.rect.y(), 0, 'f', 4)
                      .arg(card.rect.width(), 0, 'f', 4)
                      .arg(card.rect.height(), 0, 'f', 4)
                      .toUtf8()
                      .constData());
    f.set("color", colorText(card.color).constData());
    f.set("opacity", card.opacity);
    f.set("border_color", colorText(card.border).constData());
    f.set("border_width", card.borderWidth);
    f.set("radius", card.radius);
    f.set("header_color", colorText(card.header).constData());
    f.set("header_height", card.headerHeight);
    f.set_in_and_out(0, frames - 1);
    hash(f);
    p->attach(f);
    for (const auto &t : texts)
        attachText(*p, t, frames);
    attachMotion(*p, frames, motion);
    return MLT.XML(p.get());
}

QString resultsClip(const QColor &color, int frames, const Texts &texts, int fadeFrames, const QString &look)
{
    Mlt::Producer p(MLT.profile(), "color", colorText(color).constData());
    if (!p.is_valid())
        return {};
    p.set("length", frames);
    p.set_in_and_out(0, frames - 1);
    p.set("mlt_image_format", "rgba");
    if (texts.size() == 5)
        duelLayer(p, frames, QRectF(0, 0, 1, 1), texts.at(1).color, false, look, texts.at(2).color,
                  texts.last().color);
    for (const auto &t : texts)
        attachText(p, t, frames);
    attachFadeIn(p, frames, fadeFrames);
    return MLT.XML(&p);
}

QString place(const QString &undoText, const QList<Layer> &layers)
{
    auto timeline = MAIN.timelineDock();
    if (!MLT.isMultitrack() || !timeline)
        return QCoreApplication::translate("GamingTemplates", "Open or create a project with a timeline first.");
    for (const auto &l : layers)
        if (l.xml.isEmpty())
            return QCoreApplication::translate("GamingTemplates", "Could not create the part \"%1\".").arg(l.name);
    const int position = std::max(0, timeline->position());
    MAIN.undoStack()->beginMacro(undoText);
    // A new video track on top of the others for each part, bottom part
    // first; parts of one group go one after another on the same track.
    // New tracks go on top (index 0), so a group's track index is the
    // number of tracks added after it.
    QStringList added; // groups, newest first
    for (const auto &l : layers) {
        int track = l.group.isEmpty() ? -1 : int(added.indexOf(l.group));
        if (track < 0) {
            track = timeline->addVideoTrack();
            added.prepend(l.group);
            timeline->setTrackName(track, l.group.isEmpty() ? l.name : l.group);
        }
        timeline->overwrite(track, position + l.start, l.xml, false);
    }
    MAIN.undoStack()->endMacro();
    timeline->setPosition(position);
    return {};
}

} // namespace GamingTemplates::Builder
