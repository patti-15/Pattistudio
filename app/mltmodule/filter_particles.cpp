/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Particles (filter "pattistudio_particles"). Glowing
 * particles drawn over the picture: embers rising from a fire, fast sparks,
 * floating dust, snow, or twinkling magic motes. Every particle's path is
 * worked out from the clip's time and its own random numbers, so a frame
 * always looks the same when scrubbing or exporting. Light is added (like a
 * real glow), so it also works on a transparent track above the video.
 *
 * Properties (animatable unless noted):
 *   style      embers, sparks, dust, snow or magic (not animated)
 *   count      how many particles, 1..2000 (not animated)
 *   size       particle size in pixels at 1080p
 *   speed      1 = the style's natural speed
 *   angle      direction of travel in degrees (-90 = up, 90 = down)
 *   spread     how far directions vary, degrees
 *   life       seconds a particle lives (on average)
 *   wobble     sideways sway, 0..1
 *   twinkle    how much brightness flickers, 0..1
 *   glow       size and strength of the halo, 0..1
 *   opacity    0..1
 *   area_x, area_y, area_w, area_h  where particles are born (fractions)
 *   color, color2  each particle takes a colour between these (not animated)
 *   seed       a different number gives a different pattern (not animated)
 */
#include "atmos.h"

#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>

#include <cstring>

using namespace Atmos;

namespace {

enum Style { Embers, Sparks, Dust, Snow, Magic };

Style styleOf(const char *s)
{
    if (!s)
        return Embers;
    if (!strcmp(s, "sparks"))
        return Sparks;
    if (!strcmp(s, "dust"))
        return Dust;
    if (!strcmp(s, "snow"))
        return Snow;
    if (!strcmp(s, "magic"))
        return Magic;
    return Embers;
}

QColor mixColor(const mlt_color &a, const mlt_color &b, double t, double alpha)
{
    return QColor::fromRgbF(float((a.r + (b.r - a.r) * t) / 255.0), float((a.g + (b.g - a.g) * t) / 255.0),
                            float((a.b + (b.b - a.b) * t) / 255.0), float(std::clamp(alpha, 0.0, 1.0)));
}

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int writable)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    {
        // Switched off: hand the frame on in its own format, with no RGBA round trip.
        mlt_service_lock(MLT_FILTER_SERVICE(filter));
        const mlt_position pos = mlt_filter_get_position(filter, frame);
        const mlt_position len = mlt_filter_get_length2(filter, frame);
        const bool off = anim(p, "opacity", pos, len, 1.0) <= 0.0;
        mlt_service_unlock(MLT_FILTER_SERVICE(filter));
        if (off)
            return mlt_frame_get_image(frame, image, format, width, height, writable);
    }
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 2 || *height < 2 || *format != mlt_image_rgba)
        return error;

    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = mlt_filter_get_length2(filter, frame);
    const Style style = styleOf(mlt_properties_get(p, "style"));
    const int count = std::clamp(int(num(p, "count", 150)), 1, 2000);
    const double size = std::clamp(anim(p, "size", pos, len, 4.0), 0.2, 60.0);
    const double speed = std::clamp(anim(p, "speed", pos, len, 1.0), 0.0, 10.0);
    const double angle = anim(p, "angle", pos, len, -90.0) * Atmos::kPi / 180.0;
    const double spread = anim(p, "spread", pos, len, 25.0) * Atmos::kPi / 180.0;
    const double life = std::clamp(anim(p, "life", pos, len, 3.0), 0.1, 30.0);
    const double wobble = std::clamp(anim(p, "wobble", pos, len, 0.5), 0.0, 1.0);
    const double twinkle = std::clamp(anim(p, "twinkle", pos, len, 0.5), 0.0, 1.0);
    const double glow = std::clamp(anim(p, "glow", pos, len, 0.6), 0.0, 1.0);
    const double opacity = std::clamp(anim(p, "opacity", pos, len, 1.0), 0.0, 1.0);
    const double ax = anim(p, "area_x", pos, len, 0.0), ay = anim(p, "area_y", pos, len, 0.0);
    const double aw = anim(p, "area_w", pos, len, 1.0), ah = anim(p, "area_h", pos, len, 1.0);
    const mlt_color c1 = color(p, "color", 0xff8a2a);
    const mlt_color c2 = color(p, "color2", 0xffd166);
    const uint32_t seed = uint32_t(num(p, "seed", 1.0));
    const double t = seconds(filter, frame);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (opacity <= 0.0)
        return 0;

    const int W = *width, H = *height;
    const double px = H / 1080.0; // sizes are given for 1080p
    // The style's natural speed (frame heights a second) and life.
    double base = 0.10, lifeK = 1.0;
    switch (style) {
    case Sparks: base = 0.55; lifeK = 0.35; break;
    case Dust: base = 0.02; lifeK = 2.0; break;
    case Snow: base = 0.09; lifeK = 2.5; break;
    case Magic: base = 0.05; lifeK = 1.2; break;
    default: break;
    }

    QImage layer(W, H, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    QPainter painter(&layer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setCompositionMode(QPainter::CompositionMode_Plus);
    painter.setPen(Qt::NoPen);

    for (int i = 0; i < count; ++i) {
        const uint32_t key = seed * 2654435761u + uint32_t(i) * 40503u;
        auto r = [&](uint32_t k) { return rand01(key + k * 0x9e3779b9u); };
        const double lifeI = life * lifeK * (0.6 + 0.8 * r(1));
        const double clock = t + r(2) * lifeI;
        const double cycle = std::floor(clock / lifeI);
        const double age = (clock - cycle * lifeI) / lifeI; // 0..1
        auto rc = [&](uint32_t k) { return rand01(key + k * 0x9e3779b9u + uint32_t(int(cycle)) * 0x85ebca6bu); };
        // Born somewhere in the area, then travels.
        const double sx = (ax + aw * rc(3)) * W, sy = (ay + ah * rc(4)) * H;
        const double dir = angle + (rc(5) - 0.5) * spread;
        const double v = base * speed * (0.5 + rc(6)) * H;
        const double secs = age * lifeI;
        double x = sx + std::cos(dir) * v * secs, y = sy + std::sin(dir) * v * secs;
        if (style == Snow || style == Dust || style == Magic || style == Embers) {
            const double sway = wobble * H * (style == Dust ? 0.02 : 0.03) * (0.5 + rc(7));
            const double f = 0.6 + 1.2 * rc(8);
            x += -std::sin(dir) * std::sin(secs * f * 2.0 + rc(9) * 6.28) * sway;
            y += std::cos(dir) * std::sin(secs * f * 2.0 + rc(9) * 6.28) * sway * 0.5;
        }
        // Fade in and out over the life; embers shrink as they cool.
        double a = smoothstep(0.0, 0.15, age) * (1.0 - smoothstep(style == Sparks ? 0.4 : 0.65, 1.0, age));
        const double tw = 1.0 - twinkle * (0.5 + 0.5 * std::sin(t * (4.0 + 7.0 * r(10)) + r(11) * 6.28));
        a *= tw * opacity * (0.55 + 0.45 * r(12));
        double rad = size * px * (0.5 + r(13));
        if (style == Embers)
            rad *= 1.0 - 0.5 * age;
        if (style == Dust)
            a *= 0.6;
        if (a <= 0.01 || rad <= 0.05)
            continue;
        const QColor col = mixColor(c1, c2, style == Embers ? std::min(1.0, r(14) * 0.7 + age * 0.5) : r(14), a);
        const QPointF c(x, y);
        // Halo.
        if (glow > 0.0) {
            const double hr = rad * (2.5 + 6.0 * glow);
            QRadialGradient g(c, hr);
            QColor h = col;
            h.setAlphaF(float(a * (0.25 + 0.45 * glow)));
            g.setColorAt(0.0, h);
            h.setAlphaF(float(a * (0.08 + 0.12 * glow)));
            g.setColorAt(0.35, h);
            h.setAlphaF(0.f);
            g.setColorAt(1.0, h);
            painter.setBrush(g);
            painter.drawEllipse(c, hr, hr);
        }
        if (style == Sparks) {
            // A streak along its path, bright at the head.
            const double l = std::max(rad * 3, v * 0.05 * (0.6 + speed * 0.4));
            const QPointF tail(x - std::cos(dir) * l, y - std::sin(dir) * l);
            QLinearGradient g(tail, c);
            QColor h = col;
            h.setAlphaF(0.f);
            g.setColorAt(0.0, h);
            g.setColorAt(1.0, col);
            QPen pen(QBrush(g), rad * 1.1, Qt::SolidLine, Qt::RoundCap);
            painter.setPen(pen);
            painter.drawLine(tail, c);
            painter.setPen(Qt::NoPen);
        }
        // Core: hot, nearly white in the middle for light styles.
        QRadialGradient core(c, rad);
        QColor hot = col;
        if (style != Dust)
            hot = QColor::fromRgbF(float(std::min(1.0, col.redF() * 0.5 + 0.5)), float(std::min(1.0, col.greenF() * 0.5 + 0.5)),
                                   float(std::min(1.0, col.blueF() * 0.5 + 0.5)), float(a));
        core.setColorAt(0.0, hot);
        core.setColorAt(0.5, col);
        QColor edge = col;
        edge.setAlphaF(0.f);
        core.setColorAt(1.0, edge);
        painter.setBrush(core);
        painter.drawEllipse(c, rad, rad);
        // Magic motes flare into a small four-point star at their brightest.
        if (style == Magic && tw > 0.8) {
            const double fl = rad * 5.0 * (tw - 0.8) / 0.2;
            QColor s = hot;
            s.setAlphaF(float(a * 0.8));
            painter.setPen(QPen(s, std::max(0.6, rad * 0.25), Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(x - fl, y), QPointF(x + fl, y));
            painter.drawLine(QPointF(x, y - fl), QPointF(x, y + fl));
            painter.setPen(Qt::NoPen);
        }
    }
    painter.end();
    addLight(*image, W, H, layer, 0, 0, 1.0);
    return 0;
}

mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    mlt_frame_push_service(frame, filter);
    mlt_frame_push_get_image(frame, get_image);
    return frame;
}

} // namespace

extern "C" mlt_filter filter_pattistudio_particles_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set(p, "style", "embers");
    mlt_properties_set_int(p, "count", 150);
    mlt_properties_set_double(p, "size", 4.0);
    mlt_properties_set_double(p, "speed", 1.0);
    mlt_properties_set_double(p, "angle", -90.0);
    mlt_properties_set_double(p, "spread", 25.0);
    mlt_properties_set_double(p, "life", 3.0);
    mlt_properties_set_double(p, "wobble", 0.5);
    mlt_properties_set_double(p, "twinkle", 0.5);
    mlt_properties_set_double(p, "glow", 0.6);
    mlt_properties_set_double(p, "opacity", 1.0);
    mlt_properties_set_double(p, "area_x", 0.0);
    mlt_properties_set_double(p, "area_y", 0.0);
    mlt_properties_set_double(p, "area_w", 1.0);
    mlt_properties_set_double(p, "area_h", 1.0);
    mlt_properties_set(p, "color", "#ffff8a2a");
    mlt_properties_set(p, "color2", "#ffffd166");
    mlt_properties_set_int(p, "seed", 1);
    return filter;
}
