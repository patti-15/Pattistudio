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
void attachAffine(Mlt::Producer &p, const QRectF &rect, int frames)
{
    Mlt::Filter f(MLT.profile(), "affine");
    if (!f.is_valid())
        return;
    f.set(kShotcutFilterProperty, "affineSizePosition");
    f.set("background", "color:#00000000");
    // Fit (fill 0, distort 0): scaled to fit inside the rectangle.
    f.set("transition.fill", 0);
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
    f.set("shotcut:pointSize", size);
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
    attachAffine(*p, rect, frames);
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
    attachAffine(chain, rect, frames);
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

QString infoClip(int frames, const Texts &texts, const TimerText &timer)
{
    std::unique_ptr<Mlt::Producer> p(transparent(frames));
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
            f.set("bgcolour", "#99000000");
            f.set("pad", qRound(10 * H() / 1080.0));
            f.set_in_and_out(0, frames - 1);
            hash(f);
            p->attach(f);
        }
    }
    return MLT.XML(p.get());
}

QString stillClip(const QString &path, int frames, const QRectF &rect, int fadeFrames)
{
    std::unique_ptr<Mlt::Producer> opened(new Mlt::Producer(MLT.profile(), path.toUtf8().constData()));
    if (!opened->is_valid())
        return {};
    std::unique_ptr<Mlt::Producer> p(MLT.setupNewProducer(opened.get()));
    p->set("length", frames);
    p->set_in_and_out(0, frames - 1);
    attachAffine(*p, rect, frames);
    attachFadeIn(*p, frames, fadeFrames);
    return MLT.XML(p.get());
}

QString cardClip(const QColor &color, int frames, const QRectF &rect, const QColor &border, int borderPx,
                 const Texts &texts, int fadeFrames)
{
    std::unique_ptr<Mlt::Producer> p(transparent(frames));
    Mlt::Filter card(MLT.profile(), "pattistudio_card");
    if (card.is_valid()) {
        card.set(kShotcutFilterProperty, "pattistudioCard");
        card.set("rect", QStringLiteral("%1 %2 %3 %4")
                             .arg(rect.x(), 0, 'f', 4)
                             .arg(rect.y(), 0, 'f', 4)
                             .arg(rect.width(), 0, 'f', 4)
                             .arg(rect.height(), 0, 'f', 4)
                             .toUtf8()
                             .constData());
        card.set("color", colorText(color).constData());
        card.set("border_color", colorText(border).constData());
        card.set("border_width", borderPx);
        card.set_in_and_out(0, frames - 1);
        hash(card);
        p->attach(card);
    }
    for (const auto &t : texts)
        attachText(*p, t, frames);
    attachFadeIn(*p, frames, fadeFrames);
    return MLT.XML(p.get());
}

QString resultsClip(const QColor &color, int frames, const Texts &texts, int fadeFrames)
{
    Mlt::Producer p(MLT.profile(), "color", colorText(color).constData());
    if (!p.is_valid())
        return {};
    p.set("length", frames);
    p.set_in_and_out(0, frames - 1);
    p.set("mlt_image_format", "rgba");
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
    for (const auto &l : layers) {
        // A new video track on top of the others for each part, bottom part first.
        const int track = timeline->addVideoTrack();
        timeline->setTrackName(track, l.name);
        timeline->overwrite(track, position + l.start, l.xml, false);
    }
    MAIN.undoStack()->endMacro();
    timeline->setPosition(position);
    return {};
}

} // namespace GamingTemplates::Builder
