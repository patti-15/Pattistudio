/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio Gaming Toolkit: Card (filter "pattistudio_card"). A rounded
 * info card with an optional colored header band, border and shadow, drawn
 * as vectors at the frame's own size (sharp in preview and export). The
 * Cheap / Mid / Expensive template puts its text filters on top of it.
 */
#include "render.h"
#include "duelart.h"

extern "C" {
#include <framework/mlt.h>
}

#include <QImage>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {

double num(mlt_properties p, const char *name, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_get_double(p, name) : fallback;
}

QColor colorOf(mlt_properties p, const char *name, const char *fallback)
{
    return PattiRender::color(p, name, QColor(QString::fromLatin1(fallback)));
}

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 1 || *height < 1)
        return error;

    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    mlt_profile profile = mlt_service_profile(MLT_FILTER_SERVICE(filter));
    const double W = *width, H = *height;
    const double scale = H / double(profile && profile->height > 0 ? profile->height : *height);
    double x = 0.1, y = 0.1, w = 0.8, h = 0.8;
    if (const char *r = mlt_properties_get(p, "rect"))
        sscanf(r, "%lf %lf %lf %lf", &x, &y, &w, &h);
    const QRectF card(x * W, y * H, std::max(0.0, w * W), std::max(0.0, h * H));
    const QColor fill = colorOf(p, "color", "#ff1b1b1f");
    const double opacity = std::clamp(num(p, "opacity", 1), 0.0, 1.0);
    const QColor border = colorOf(p, "border_color", "#ffe01f3d");
    const double borderWidth = std::max(0.0, num(p, "border_width", 3)) * scale;
    const double radius = std::max(0.0, num(p, "radius", 18)) * scale;
    const double shadow = std::clamp(num(p, "shadow", 40), 0.0, 100.0);
    const QColor header = colorOf(p, "header_color", "#ffe01f3d");
    const double headerHeight = std::clamp(num(p, "header_height", 0), 0.0, 1.0) * card.height();
    // Patti'studio: opt-in plate behind the editable Head to Head text.
    const int duel = mlt_properties_get_int(p, "patti_duel");
    const auto look = QString::fromUtf8(mlt_properties_get(p, "patti_look"));
    const bool right = mlt_properties_get_int(p, "patti_right");
    const double seconds = duel ? mlt_filter_get_position(filter, frame) /
        std::max(1., profile ? mlt_profile_fps(profile) : 25.) : 0.;
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (card.isEmpty())
        return 0;

    PattiRender::ensureApplication();
    QImage canvas(*image, *width, *height, *width * 4, QImage::Format_RGBA8888);
    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing);
    if (duel) {
        const double phase = .5 - .5 * std::cos(seconds * 2.2);
        if (duel == 2)
            DuelArt::screen(painter, fill, border, header, phase, look);
        else
            DuelArt::ribbon(painter, card, fill, right, phase, look);
        return 0;
    }
    QPainterPath shape;
    shape.addRoundedRect(card, radius, radius);
    if (shadow > 0) {
        // A soft drop shadow: drawn small, blurred, scaled back up.
        QImage layer(canvas.size() / 2, QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        {
            QPainter lp(&layer);
            lp.setRenderHint(QPainter::Antialiasing);
            lp.scale(0.5, 0.5);
            lp.translate(0, 10 * scale);
            lp.fillPath(shape, QColor(0, 0, 0, int(2.55 * shadow)));
        }
        PattiRender::blur(layer, std::max(1, int(12 * scale)));
        painter.drawImage(QRectF(QPointF(0, 0), QSizeF(canvas.size())), layer);
    }
    painter.save();
    painter.setOpacity(opacity);
    painter.fillPath(shape, fill);
    if (headerHeight > 0) {
        painter.setClipPath(shape);
        painter.fillRect(QRectF(card.topLeft(), QSizeF(card.width(), headerHeight)), header);
        painter.setClipping(false);
    }
    painter.restore();
    if (borderWidth > 0) {
        painter.setPen(QPen(border, borderWidth));
        painter.setBrush(Qt::NoBrush);
        const double inset = borderWidth / 2;
        painter.drawRoundedRect(card.adjusted(inset, inset, -inset, -inset), std::max(0.0, radius - inset),
                                std::max(0.0, radius - inset));
    }
    return 0;
}

mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    mlt_frame_push_service(frame, filter);
    mlt_frame_push_get_image(frame, get_image);
    return frame;
}

} // namespace

extern "C" mlt_filter filter_pattistudio_card_init(mlt_profile, mlt_service_type, const char *, char *)
{
    PattiRender::ensureApplication();
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set(p, "rect", "0.1 0.1 0.8 0.8");
    mlt_properties_set(p, "color", "#ff1b1b1f");
    mlt_properties_set_double(p, "opacity", 0.92);
    mlt_properties_set(p, "border_color", "#ffe01f3d");
    mlt_properties_set_double(p, "border_width", 3);
    mlt_properties_set_double(p, "radius", 18);
    mlt_properties_set_double(p, "shadow", 40);
    mlt_properties_set(p, "header_color", "#ffe01f3d");
    mlt_properties_set_double(p, "header_height", 0);
    return filter;
}
