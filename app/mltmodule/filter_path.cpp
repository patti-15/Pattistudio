/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio Gaming Toolkit: Animated Path (filter "pattistudio_path").
 * Draws a route (straight or curved, solid, dashed or dotted, with outline,
 * glow and an arrow head) over the frame and reveals it from the first
 * point to the last at an even speed along its length. Everything is
 * vector data in the filter's properties, drawn at the frame's own size,
 * so preview and export match and the route stays editable.
 */
#include "pathgeometry.h"
#include "render.h"

extern "C" {
#include <framework/mlt.h>
}

#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace {

struct Timing
{
    double progress = 1; // 0..1 of the route shown
    double alpha = 1;    // fade in / out
};

// The reveal at `pos` frames into the filter (length `len`).
Timing timing(mlt_properties p, mlt_position pos, mlt_position len, double fps)
{
    Timing t;
    const double s = pos / fps;
    const double clip = len / fps;
    const QString mode = QString::fromUtf8(mlt_properties_get(p, "progress_mode"));
    if (mode == QLatin1String("manual")) {
        t.progress = std::clamp(mlt_properties_anim_get_double(p, "progress", pos, len) / 100.0, 0.0, 1.0);
    } else {
        const double delay = std::max(0.0, mlt_properties_get_double(p, "delay"));
        const double duration = std::max(0.0, mlt_properties_get_double(p, "duration"));
        const double raw = duration > 0 ? (s - delay) / duration : (s >= delay ? 1 : 0);
        t.progress = PattiPath::ease(QString::fromUtf8(mlt_properties_get(p, "easing")), raw);
    }
    const double fadeIn = std::max(0.0, mlt_properties_get_double(p, "fade_in"));
    const double fadeOut = std::max(0.0, mlt_properties_get_double(p, "fade_out"));
    const double delay = mode == QLatin1String("manual") ? 0.0 : std::max(0.0, mlt_properties_get_double(p, "delay"));
    if (fadeIn > 0 && s < delay + fadeIn)
        t.alpha *= std::clamp((s - delay) / fadeIn, 0.0, 1.0);
    if (fadeOut > 0) {
        // Hold: how long the whole route stays after the reveal; 0 = to the
        // end of the clip. The fade out follows the hold.
        const double hold = std::max(0.0, mlt_properties_get_double(p, "hold"));
        double outStart = clip - fadeOut;
        if (hold > 0 && mode != QLatin1String("manual"))
            outStart = std::min(outStart,
                                delay + std::max(0.0, mlt_properties_get_double(p, "duration")) + hold);
        if (s > outStart)
            t.alpha *= std::clamp(1 - (s - outStart) / fadeOut, 0.0, 1.0);
    } else {
        const double hold = std::max(0.0, mlt_properties_get_double(p, "hold"));
        if (hold > 0 && mode != QLatin1String("manual")
            && s > delay + std::max(0.0, mlt_properties_get_double(p, "duration")) + hold)
            t.alpha = 0;
    }
    return t;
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
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = std::max<mlt_position>(1, mlt_filter_get_length2(filter, frame));
    mlt_profile profile = mlt_service_profile(MLT_FILTER_SERVICE(filter));
    const double fps = profile ? mlt_profile_fps(profile) : 25.0;
    const double scale = *height / double(profile && profile->height > 0 ? profile->height : *height);

    PattiRender::Stroke stroke = PattiRender::Stroke::fromProperties(p, pos, len, scale);
    // Position / Scale / Rotation (keyframable) apply to the whole route.
    const double moveX = mlt_properties_anim_get_double(p, "offset_x", pos, len);
    const double moveY = mlt_properties_anim_get_double(p, "offset_y", pos, len);
    const double zoom = std::max(0.01, mlt_properties_anim_get_double(p, "scale", pos, len));
    const double turn = mlt_properties_anim_get_double(p, "rotation", pos, len);
    const QVector<QPointF> points = PattiPath::transform(
        PattiPath::parsePoints(QString::fromUtf8(mlt_properties_get(p, "points"))), *width, *height,
        moveX, moveY, zoom, turn);
    stroke.width *= zoom;
    stroke.outlineWidth *= zoom;
    stroke.arrowSize *= zoom;
    const bool curved = mlt_properties_get_int(p, "curved");
    const QString direction = QString::fromUtf8(mlt_properties_get(p, "direction"));
    const bool arrow = mlt_properties_get_int(p, "arrow");
    const bool follow = mlt_properties_get_int(p, "arrow_follow");
    const Timing t = timing(p, pos, len, fps);
    const double opacity = std::clamp(mlt_properties_anim_get_double(p, "opacity", pos, len), 0.0, 1.0);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));

    stroke.alpha = opacity * t.alpha;
    if (points.size() < 2 || stroke.alpha <= 0 || t.progress <= 0)
        return 0;

    const PattiPath::Polyline line(PattiPath::buildPath(points, curved, *width, *height));
    if (line.isEmpty())
        return 0;
    const double total = line.length();
    const bool reverse = direction == QLatin1String("reverse");
    // The visible part and where its moving end (the tip) is.
    double from = 0, to = total * t.progress;
    if (reverse) {
        from = total * (1 - t.progress);
        to = total;
    }
    const double tip = reverse ? from : to;
    const bool showArrow = arrow && (follow || t.progress >= 1);
    double angle = line.angleAt(tip, std::max(4.0, stroke.width * 2));
    if (reverse)
        angle += M_PI;
    // Stop the line under the arrow so its end does not poke out.
    // The arrow grows in with the first part of the route.
    const double shown = reverse ? total - tip : tip;
    const double arrowLength = std::min(stroke.arrowSize, shown);
    if (showArrow) {
        if (reverse)
            from = std::min(to, from + arrowLength * 0.6);
        else
            to = std::max(from, to - arrowLength * 0.6);
    }

    QImage canvas(*image, *width, *height, *width * 4, QImage::Format_RGBA8888);
    {
        QPainter painter(&canvas);
        painter.setRenderHint(QPainter::Antialiasing);
        const QPainterPath visible = line.subPath(from, to);
        QPainterPath head;
        if (showArrow)
            head = PattiRender::arrowHead(line.pointAt(tip), angle, arrowLength, stroke.arrowStyle);
        PattiRender::drawStroke(painter, canvas.size(), visible, head, stroke);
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

extern "C" mlt_filter filter_pattistudio_path_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set(p, "points", "0.2,0.7;0.4,0.45;0.6,0.55;0.8,0.3");
    mlt_properties_set_int(p, "curved", 1);
    mlt_properties_set(p, "style", "solid");
    mlt_properties_set(p, "color", "#ffe0202a");
    mlt_properties_set_double(p, "width", 10);
    mlt_properties_set_double(p, "opacity", 1);
    mlt_properties_set_double(p, "offset_x", 0);
    mlt_properties_set_double(p, "offset_y", 0);
    mlt_properties_set_double(p, "scale", 1);
    mlt_properties_set_double(p, "rotation", 0);
    mlt_properties_set_double(p, "glow", 40);
    mlt_properties_set(p, "glow_color", "#ffff3040");
    mlt_properties_set(p, "outline_color", "#ff000000");
    mlt_properties_set_double(p, "outline_width", 2);
    mlt_properties_set_double(p, "softness", 0);
    mlt_properties_set_double(p, "dash_length", 3);
    mlt_properties_set_double(p, "dash_gap", 2);
    mlt_properties_set_int(p, "arrow", 1);
    mlt_properties_set_int(p, "arrow_follow", 1);
    mlt_properties_set_double(p, "arrow_size", 34);
    mlt_properties_set(p, "arrow_color", "");
    mlt_properties_set(p, "arrow_style", "triangle");
    mlt_properties_set(p, "progress_mode", "auto");
    mlt_properties_set_double(p, "progress", 100);
    mlt_properties_set_double(p, "delay", 0);
    mlt_properties_set_double(p, "duration", 2);
    mlt_properties_set(p, "easing", "ease_in_out");
    mlt_properties_set(p, "direction", "forward");
    mlt_properties_set_double(p, "hold", 0);
    mlt_properties_set_double(p, "fade_in", 0);
    mlt_properties_set_double(p, "fade_out", 0.4);
    return filter;
}
