/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Rune Circle (filter "pattistudio_runecircle"). A glowing
 * magic circle drawn over the picture, its rings turning at different speeds:
 * a ring of tick marks, a band of triangles, a ring of runes and a star in
 * the middle. Can lie flat on the floor (tilt) and pulse. The runes are made
 * of strokes (no font), so they look the same on every computer. The light
 * is added like a real glow, so the circle also works on a transparent track.
 *
 * Properties (animatable unless noted):
 *   x, y       centre, fractions of the frame
 *   size       diameter, fraction of the frame height
 *   rotation   start angle in degrees
 *   speed      turning speed, degrees a second
 *   tilt       0 = facing the camera, up to 80 = lying on the floor
 *   thickness  line weight, 0.3..4
 *   glow       halo strength, 0..1
 *   pulse      0..1, the light breathes
 *   opacity    0..1
 *   style      arcane (all rings, default), runes (no triangles) or
 *              simple (rings and ticks) (not animated)
 *   color      the lines' colour; color2 the runes and star (not animated)
 *   blend      "add" (glowing light, default) or "normal" (solid lines that
 *              keep their colour on bright pictures) (not animated)
 */
#include "atmos.h"
#include "render.h"

#include <QPainter>
#include <QPainterPath>

#include <cstdlib>
#include <cstring>

using namespace Atmos;

namespace {

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int writable)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    {
        // Switched off: hand the frame on in its own format, with no RGBA round trip.
        mlt_service_lock(MLT_FILTER_SERVICE(filter));
        const mlt_position pos = mlt_filter_get_position(filter, frame);
        const mlt_position len = mlt_filter_get_length2(filter, frame);
        const bool off = anim(p, "opacity", pos, len, 0.8) <= 0.0;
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
    const double cx = anim(p, "x", pos, len, 0.5), cy = anim(p, "y", pos, len, 0.5);
    const double size = std::clamp(anim(p, "size", pos, len, 0.8), 0.02, 4.0);
    const double rotation = anim(p, "rotation", pos, len, 0.0);
    const double speed = anim(p, "speed", pos, len, 8.0);
    const double tilt = std::clamp(anim(p, "tilt", pos, len, 0.0), 0.0, 80.0);
    const double thickness = std::clamp(anim(p, "thickness", pos, len, 1.0), 0.3, 4.0);
    const double glow = std::clamp(anim(p, "glow", pos, len, 0.6), 0.0, 1.0);
    const double pulse = std::clamp(anim(p, "pulse", pos, len, 0.2), 0.0, 1.0);
    double opacity = std::clamp(anim(p, "opacity", pos, len, 0.8), 0.0, 1.0);
    const char *styleName = mlt_properties_get(p, "style");
    const int style = !styleName ? 0 : !strcmp(styleName, "simple") ? 2 : !strcmp(styleName, "runes") ? 1 : 0;
    const char *blendName = mlt_properties_get(p, "blend");
    const bool over = blendName && !strcmp(blendName, "normal");
    const mlt_color m1 = color(p, "color", 0x39ff14);
    const mlt_color m2 = color(p, "color2", 0xffd166);
    const double t = seconds(filter, frame);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    opacity *= 1.0 - pulse * 0.45 * (0.5 + 0.5 * std::sin(t * 2.0 * Atmos::kPi * 0.6));
    if (opacity <= 0.0)
        return 0;

    const int W = *width, H = *height;
    const double R = size * H / 2.0;
    const double squash = std::cos(tilt * Atmos::kPi / 180.0);
    const int margin = int(R * 0.25) + 8;
    const int lw = int(2 * R) + 2 * margin, lh = int(2 * R * squash) + 2 * margin;
    const int ox = int(std::floor(cx * W - lw / 2.0)), oy = int(std::floor(cy * H - lh / 2.0));
    if (ox >= W || oy >= H || ox + lw <= 0 || oy + lh <= 0 || lw > 16384 || lh > 16384)
        return 0;

    // A large circle is drawn at half size and stretched smoothly while it is
    // added: its lines stay several pixels wide, so this keeps them clean and
    // makes it about four times lighter.
    const int ds = (R > 280.0 && !getenv("PATTISTUDIO_RUNE_FULL")) ? 2 : 1;
    QImage layer((lw + ds - 1) / ds, (lh + ds - 1) / ds, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    QPainter painter(&layer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(1.0 / ds, 1.0 / ds);
    painter.translate(lw / 2.0, lh / 2.0);
    painter.scale(1.0, squash);
    const double w = std::max(0.8, thickness * R / 190.0);
    const QColor a(m1.r, m1.g, m1.b), b(m2.r, m2.g, m2.b);
    auto pen = [&](const QColor &c, double width, double alpha) {
        QColor k = c;
        k.setAlphaF(float(std::clamp(alpha, 0.0, 1.0)));
        QPen p(k, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        return p;
    };
    painter.setBrush(Qt::NoBrush);
    const double spin = rotation + speed * t;

    // Lines are gathered into a few paths (one per colour and weight) and
    // drawn once each: far fewer state changes than drawing them one by one.
    auto ring = [](QPainterPath &path, double r) { path.addEllipse(QPointF(0, 0), r, r); };
    auto line = [](QPainterPath &path, const QTransform &m, QPointF a, QPointF b) {
        path.moveTo(m.map(a));
        path.lineTo(m.map(b));
    };
    auto stroke = [&](const QPainterPath &path, const QColor &c, double width, double alpha) {
        painter.strokePath(path, pen(c, width, alpha));
    };

    // Outer rings and ticks.
    {
        QPainterPath heavy, light, bigTicks, smallTicks;
        ring(heavy, R * 0.98);
        ring(light, R * 0.92);
        for (int i = 0; i < 120; ++i) {
            QTransform m;
            m.rotate(spin + i * 3.0);
            if (i % 5 == 0)
                line(bigTicks, m, QPointF(R * 0.925, 0), QPointF(R * 0.965, 0));
            else
                line(smallTicks, m, QPointF(R * 0.935, 0), QPointF(R * 0.965, 0));
        }
        stroke(heavy, a, w * 2.2, 1.0);
        stroke(light, a, w, 0.85);
        stroke(bigTicks, a, w * 1.2, 0.95);
        stroke(smallTicks, a, w * 0.7, 0.6);
    }

    // Band of triangles turning the other way, with a bead in each.
    if (style == 0) {
        QPainterPath rings, tris, beads;
        ring(rings, R * 0.84);
        ring(rings, R * 0.74);
        for (int i = 0; i < 24; ++i) {
            QTransform m;
            m.rotate(-spin * 0.6 + i * 15.0);
            tris.moveTo(m.map(QPointF(R * 0.755, -R * 0.035)));
            tris.lineTo(m.map(QPointF(R * 0.825, 0)));
            tris.lineTo(m.map(QPointF(R * 0.755, R * 0.035)));
            tris.closeSubpath();
            beads.addEllipse(m.map(QPointF(R * 0.785, 0)), w * 1.1, w * 1.1);
        }
        stroke(rings, a, w, 0.8);
        stroke(tris, a, w * 0.9, 0.9);
        QColor bead = b;
        bead.setAlphaF(0.9f);
        painter.fillPath(beads, bead);
    }

    // Ring of runes.
    if (style != 2) {
        const double rr = style == 0 ? 0.645 : 0.8;
        QPainterPath rings, runes;
        ring(rings, R * (rr + 0.07));
        ring(rings, R * (rr - 0.07));
        const int count = 18;
        const double s = R * 0.035;
        static const int segs[][4] = {{0, 0, 0, 2}, {1, 0, 1, 2}, {2, 0, 2, 2}, {0, 0, 2, 0}, {0, 1, 2, 1},
                                      {0, 2, 2, 2}, {0, 0, 2, 2}, {2, 0, 0, 2}, {1, 0, 2, 1}, {0, 1, 1, 2},
                                      {1, 0, 0, 1}, {2, 1, 1, 2}, {0, 0, 1, 1}, {1, 1, 2, 2}};
        const int n = sizeof(segs) / sizeof(segs[0]);
        for (int i = 0; i < count; ++i) {
            QTransform m;
            m.rotate(spin * 0.4 + i * 360.0 / count);
            m.translate(R * rr, 0);
            m.rotate(90);
            const uint32_t seed = 101u + uint32_t(i) * 7919u;
            line(runes, m, QPointF(0, -s), QPointF(0, s)); // every rune has a stem
            const int strokes = 2 + int(rand01(seed) * 2.0);
            for (int k = 0; k < strokes; ++k) {
                const int *g = segs[int(rand01(seed + 17u * (k + 1)) * n) % n];
                line(runes, m, QPointF((g[0] - 1) * s * 0.6, (g[1] - 1) * s), QPointF((g[2] - 1) * s * 0.6, (g[3] - 1) * s));
            }
        }
        stroke(rings, b, w * 0.8, 0.7);
        stroke(runes, b, w * 1.1, 0.95);
    }

    // Middle: a star of two triangles inside a ring, and a small eye.
    {
        const double inner = style == 2 ? 0.8 : 0.52;
        QTransform m;
        m.rotate(-spin * 0.25);
        QPainterPath outer, star, mid, eye, spokes;
        ring(outer, R * inner);
        if (style != 2) {
            for (int k = 0; k < 2; ++k) {
                for (int i = 0; i < 3; ++i) {
                    const double ang = (k * 60.0 + i * 120.0 - 90.0) * Atmos::kPi / 180.0;
                    const QPointF q = m.map(QPointF(std::cos(ang) * R * inner, std::sin(ang) * R * inner));
                    i ? star.lineTo(q) : star.moveTo(q);
                }
                star.closeSubpath();
            }
            ring(mid, R * inner * 0.5);
            ring(eye, R * 0.07);
        } else {
            for (int i = 0; i < 8; ++i) {
                QTransform r = m;
                r.rotate(i * 45.0);
                line(spokes, r, QPointF(R * inner * 0.2, 0), QPointF(R * inner * 0.95, 0));
            }
        }
        stroke(outer, a, w * 1.4, 0.95);
        if (style != 2) {
            stroke(star, b, w * 1.1, 0.85);
            stroke(mid, a, w, 0.8);
            stroke(eye, b, w * 1.6, 1.0);
        } else {
            stroke(spokes, a, w, 0.7);
        }
    }
    painter.end();

    // Halo: a soft, wider copy worked out at a quarter size and stretched
    // back while it is added, under the crisp lines.
    if (glow > 0.0) {
        const int f = 4;
        QImage small = layer.scaled(std::max(2, lw / f), std::max(2, lh / f), Qt::IgnoreAspectRatio,
                                    ds == 1 ? Qt::SmoothTransformation : Qt::FastTransformation);
        PattiRender::blur(small, std::max(2, int(R / 36.0 * (0.5 + glow))));
        addLightScaled(*image, W, H, small, f, ox, oy, opacity * (1.2 + 3.0 * glow));
    }
    if (ds == 1)
        addLight(*image, W, H, layer, ox, oy, opacity, over);
    else
        addLightScaled(*image, W, H, layer, ds, ox, oy, opacity, over);
    return 0;
}

mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    mlt_frame_push_service(frame, filter);
    mlt_frame_push_get_image(frame, get_image);
    return frame;
}

} // namespace

extern "C" mlt_filter filter_pattistudio_runecircle_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "x", 0.5);
    mlt_properties_set_double(p, "y", 0.5);
    mlt_properties_set_double(p, "size", 0.8);
    mlt_properties_set_double(p, "rotation", 0.0);
    mlt_properties_set_double(p, "speed", 8.0);
    mlt_properties_set_double(p, "tilt", 0.0);
    mlt_properties_set_double(p, "thickness", 1.0);
    mlt_properties_set_double(p, "glow", 0.6);
    mlt_properties_set_double(p, "pulse", 0.2);
    mlt_properties_set_double(p, "opacity", 0.8);
    mlt_properties_set(p, "style", "arcane");
    mlt_properties_set(p, "color", "#ff39ff14");
    mlt_properties_set(p, "color2", "#ffffd166");
    mlt_properties_set(p, "blend", "add");
    return filter;
}
