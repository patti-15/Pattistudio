/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio Gaming Toolkit: Callout (filter "pattistudio_callout").
 * An anchor point on a target, a connector line and a text box, drawn as
 * vectors at the frame's own size. The anchor and the box are keyframable
 * (manual tracking: the line follows the anchor), and each part has its own
 * intro timing; the outro plays the parts in reverse.
 *
 * The data model keeps the target as its own animated point (anchor_x,
 * anchor_y) so automatic motion tracking can later write the same keys.
 */
#include "pathgeometry.h"
#include "render.h"

extern "C" {
#include <framework/mlt.h>
}

#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QTextLayout>
#include <QTextOption>

#include <algorithm>
#include <cmath>

namespace {

double prop(mlt_properties p, const char *name, mlt_position pos, mlt_position len)
{
    return mlt_properties_anim_get_double(p, name, pos, len);
}

double num(mlt_properties p, const char *name, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_get_double(p, name) : fallback;
}

QString str(mlt_properties p, const char *name, const QString &fallback = {})
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? QString::fromUtf8(v) : fallback;
}

// 0..1 progress of a part that starts at `delay` and lasts `duration`.
double stage(double s, double delay, double duration)
{
    if (duration <= 0)
        return s >= delay ? 1 : 0;
    return std::clamp((s - delay) / duration, 0.0, 1.0);
}

QPointF boxEdgePoint(const QRectF &box, const QPointF &from)
{
    // The middle of the box side facing the anchor.
    const QPointF c = box.center();
    const double dx = from.x() - c.x(), dy = from.y() - c.y();
    if (std::abs(dx) * box.height() > std::abs(dy) * box.width())
        return QPointF(dx < 0 ? box.left() : box.right(), c.y());
    return QPointF(c.x(), dy < 0 ? box.top() : box.bottom());
}

QPainterPath anchorShape(const QString &style, const QPointF &c, double size)
{
    QPainterPath path;
    const double r = size / 2;
    if (style == QLatin1String("dot")) {
        path.addEllipse(c, r * 0.45, r * 0.45);
    } else if (style == QLatin1String("crosshair")) {
        path.moveTo(c.x() - r, c.y());
        path.lineTo(c.x() - r * 0.35, c.y());
        path.moveTo(c.x() + r * 0.35, c.y());
        path.lineTo(c.x() + r, c.y());
        path.moveTo(c.x(), c.y() - r);
        path.lineTo(c.x(), c.y() - r * 0.35);
        path.moveTo(c.x(), c.y() + r * 0.35);
        path.lineTo(c.x(), c.y() + r);
        path.addEllipse(c, r * 0.7, r * 0.7);
    } else {
        path.addEllipse(c, r, r); // circle (filled) and ring (stroked)
    }
    return path;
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
    const double W = *width, H = *height;
    const double scale = H / double(profile && profile->height > 0 ? profile->height : *height);
    const double s = pos / fps, clipSeconds = std::max<mlt_position>(1, len - 1) / fps;

    // Geometry (normalized, keyframable).
    const QPointF anchor(prop(p, "anchor_x", pos, len) * W, prop(p, "anchor_y", pos, len) * H);
    const QPointF boxPos(prop(p, "box_x", pos, len) * W, prop(p, "box_y", pos, len) * H);
    const double opacity = std::clamp(prop(p, "opacity", pos, len), 0.0, 1.0);

    // Text and box.
    const QString text = str(p, "text");
    QFont font(str(p, "font", QStringLiteral("Segoe UI")));
    font.setPixelSize(std::max(1, int(std::lround(num(p, "font_size", 42) * scale))));
    const QString weight = str(p, "font_weight", QStringLiteral("bold"));
    font.setWeight(weight == QLatin1String("normal") ? QFont::Normal
                   : weight == QLatin1String("black") ? QFont::Black
                                                       : QFont::Bold);
    const QString align = str(p, "align", QStringLiteral("left"));
    const double padding = num(p, "padding", 18) * scale;
    const bool autoSize = num(p, "auto_size", 1) != 0;
    double boxW = num(p, "box_width", 0.28) * W;
    double boxH = num(p, "box_height", 0.12) * H;

    // Animation timing (seconds from the clip start).
    const double aIn = num(p, "anchor_in", 0.25), aDelay = num(p, "anchor_delay", 0);
    const double lIn = num(p, "line_in", 0.35), lDelay = num(p, "line_delay", 0.2);
    const double bIn = num(p, "box_in", 0.25), bDelay = num(p, "box_delay", 0.5);
    const double tIn = num(p, "text_in", 0.4), tDelay = num(p, "text_delay", 0.7);
    const double outDur = std::max(0.0, num(p, "out_duration", 0.6));
    const bool outro = num(p, "out", 1) != 0;
    double fa = stage(s, aDelay, aIn), fl = stage(s, lDelay, lIn), fb = stage(s, bDelay, bIn),
           ft = stage(s, tDelay, tIn);
    if (outro && outDur > 0 && s > clipSeconds - outDur) {
        // Reverse order: text, box, line, anchor, each a quarter of the outro.
        const double o = (s - (clipSeconds - outDur)) / outDur; // 0..1
        auto part = [o](int i) { return std::clamp(1.0 - (o - i * 0.25) / 0.25, 0.0, 1.0); };
        ft = std::min(ft, part(0));
        fb = std::min(fb, part(1));
        fl = std::min(fl, part(2));
        fa = std::min(fa, part(3));
    }

    PattiRender::Stroke line = PattiRender::Stroke::fromProperties(p, pos, len, scale, "line_");
    line.style = str(p, "line_style_dash", QStringLiteral("solid"));
    line.glow = num(p, "line_glow", 0);
    line.glowColor = PattiRender::color(p, "line_color", line.color);
    line.outlineWidth = 0;
    line.alpha = opacity * std::clamp(num(p, "line_opacity", 1), 0.0, 1.0);
    const QString shape = str(p, "line_style", QStringLiteral("elbow"));
    const double lengthShare = std::clamp(num(p, "line_length", 100) / 100.0, 0.0, 1.0);

    const QString anchorStyle = str(p, "anchor_style", QStringLiteral("ring"));
    const double anchorSize = num(p, "anchor_size", 26) * scale;
    const QColor anchorColor = PattiRender::color(p, "anchor_color", QColor(224, 31, 61));
    const double anchorOpacity = std::clamp(num(p, "anchor_opacity", 1), 0.0, 1.0);
    const QColor anchorOutline = PattiRender::color(p, "anchor_outline_color", QColor(0, 0, 0));
    const double anchorOutlineW = num(p, "anchor_outline", 2) * scale;
    const double anchorGlow = num(p, "anchor_glow", 40);

    const QColor textColor = PattiRender::color(p, "text_color", QColor(255, 255, 255));
    QColor bg = PattiRender::color(p, "bg_color", QColor(20, 20, 24));
    bg.setAlphaF(bg.alphaF() * std::clamp(num(p, "bg_opacity", 0.85), 0.0, 1.0));
    const QColor border = PattiRender::color(p, "border_color", QColor(224, 31, 61));
    const double borderW = num(p, "border_width", 3) * scale;
    const double radius = num(p, "corner_radius", 10) * scale;
    const double shadow = num(p, "shadow", 40);
    const double glow = num(p, "glow", 0);
    const QColor glowColor = PattiRender::color(p, "glow_color", border);
    const QPointF bend(num(p, "bend", 0.5), 0);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));

    if (opacity <= 0)
        return 0;
    PattiRender::ensureApplication();

    // Text layout (wrapped to the box width; auto size fits the text).
    QTextOption option;
    option.setWrapMode(QTextOption::WordWrap);
    option.setAlignment(align == QLatin1String("center") ? Qt::AlignHCenter
                        : align == QLatin1String("right") ? Qt::AlignRight
                                                           : Qt::AlignLeft);
    const QFontMetricsF metrics(font);
    if (autoSize) {
        const double maxW = std::max(40.0, boxW - 2 * padding);
        const QRectF needed = metrics.boundingRect(QRectF(0, 0, maxW, 1e6),
                                                   Qt::TextWordWrap | int(option.alignment()), text);
        const double longest = text.isEmpty() ? 0 : needed.width();
        boxW = std::min(boxW, longest + 2 * padding + 1);
        boxW = std::max(boxW, 2 * padding + metrics.height());
        boxH = needed.height() + 2 * padding;
    }
    const QRectF box(boxPos, QSizeF(boxW, boxH));

    QImage canvas(*image, *width, *height, *width * 4, QImage::Format_RGBA8888);
    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    // Connector: anchor -> box edge, drawn on from the anchor.
    if (fl > 0 && shape != QLatin1String("none")) {
        const QPointF end = boxEdgePoint(box, anchor);
        QPainterPath path(anchor);
        if (shape == QLatin1String("straight")) {
            path.lineTo(end);
        } else if (shape == QLatin1String("curved")) {
            const QPointF mid = (anchor + end) / 2;
            const QPointF d = end - anchor;
            const QPointF normal(-d.y(), d.x());
            path.quadTo(mid + normal * (0.25 + (bend.x() - 0.5) * 0.8), end);
        } else {
            // Elbow: along x to the bend, then to the box.
            const bool sideways = std::abs(end.x() - anchor.x()) >= std::abs(end.y() - anchor.y());
            if (sideways) {
                const double x = anchor.x() + (end.x() - anchor.x()) * bend.x();
                path.lineTo(x, anchor.y());
                path.lineTo(x, end.y());
            } else {
                const double y = anchor.y() + (end.y() - anchor.y()) * bend.x();
                path.lineTo(anchor.x(), y);
                path.lineTo(end.x(), y);
            }
            path.lineTo(end);
        }
        const PattiPath::Polyline poly(path);
        const double total = poly.length() * lengthShare;
        const double startGap = anchorStyle == QLatin1String("none") ? 0 : anchorSize * 0.5;
        if (total > startGap)
            PattiRender::drawStroke(painter, canvas.size(), poly.subPath(startGap, startGap + (total - startGap) * fl),
                                    QPainterPath(), line);
    }

    // Anchor: pops in (scale with a little overshoot), stays on the target.
    if (fa > 0 && anchorStyle != QLatin1String("none")) {
        const double pop = fa < 1 ? std::sin(fa * M_PI * 0.75) / std::sin(M_PI * 0.75) : 1.0;
        const QPainterPath a = anchorShape(anchorStyle, anchor, anchorSize * std::max(0.05, pop));
        painter.save();
        painter.setOpacity(opacity * anchorOpacity * std::min(1.0, fa * 2));
        if (anchorGlow > 0) {
            PattiRender::Stroke g;
            g.color = anchorColor;
            g.glowColor = anchorColor;
            g.width = std::max(2.0, anchorSize * 0.12);
            g.glow = anchorGlow;
            g.alpha = 1;
            g.outlineWidth = 0;
            PattiRender::drawStroke(painter, canvas.size(), a, QPainterPath(), g);
        }
        const bool filled = anchorStyle == QLatin1String("circle") || anchorStyle == QLatin1String("dot");
        if (anchorOutlineW > 0)
            painter.strokePath(a, QPen(anchorOutline, std::max(2.0, anchorSize * 0.12) + 2 * anchorOutlineW,
                                       Qt::SolidLine, Qt::RoundCap));
        if (filled)
            painter.fillPath(a, anchorColor);
        painter.strokePath(a, QPen(anchorColor, std::max(2.0, anchorSize * 0.12), Qt::SolidLine, Qt::RoundCap));
        painter.restore();
    }

    // Box: grows from the connector side.
    if (fb > 0) {
        const double e = PattiPath::ease(QStringLiteral("ease_out"), fb);
        const QPointF edge = boxEdgePoint(box, anchor);
        QRectF b = box;
        b = QRectF(edge + (box.topLeft() - edge) * e, edge + (box.bottomRight() - edge) * e).normalized();
        QPainterPath shapePath;
        shapePath.addRoundedRect(b, std::min(radius, std::min(b.width(), b.height()) / 2),
                                 std::min(radius, std::min(b.width(), b.height()) / 2));
        painter.save();
        painter.setOpacity(opacity * std::min(1.0, fb * 1.5));
        if (shadow > 0 || glow > 0) {
            QImage layer(canvas.size() / 2, QImage::Format_ARGB32_Premultiplied);
            layer.fill(Qt::transparent);
            {
                QPainter l(&layer);
                l.setRenderHint(QPainter::Antialiasing);
                l.scale(0.5, 0.5);
                if (shadow > 0) {
                    QColor sc(0, 0, 0, int(255 * std::min(1.0, shadow / 70.0)));
                    l.fillPath(shapePath.translated(6 * scale, 8 * scale), sc);
                }
                if (glow > 0)
                    l.strokePath(shapePath, QPen(glowColor, std::max(2.0, borderW) * (2 + glow / 25.0)));
            }
            PattiRender::blur(layer, std::max(1, int(6 * scale + glow / 10.0)));
            painter.drawImage(QRectF(QPointF(0, 0), QSizeF(canvas.size())), layer);
        }
        painter.fillPath(shapePath, bg);
        if (borderW > 0)
            painter.strokePath(shapePath, QPen(border, borderW));
        painter.restore();
    }

    // Text: typed in, a character at a time with a soft edge.
    if (ft > 0 && fb >= 1 && !text.isEmpty()) {
        const QRectF inner = box.adjusted(padding, padding, -padding, -padding);
        QTextLayout layout(text, font);
        layout.setTextOption(option);
        layout.beginLayout();
        double y = 0;
        while (true) {
            QTextLine l = layout.createLine();
            if (!l.isValid())
                break;
            l.setLineWidth(inner.width());
            l.setPosition(QPointF(0, y));
            y += l.height();
        }
        layout.endLayout();
        const int shown = int(std::ceil(text.size() * ft));
        painter.save();
        painter.setOpacity(opacity);
        painter.setPen(textColor);
        painter.setClipRect(box);
        for (int i = 0; i < layout.lineCount(); ++i) {
            const QTextLine l = layout.lineAt(i);
            const int from = l.textStart();
            const int count = std::clamp(shown - from, 0, l.textLength());
            if (count <= 0)
                break;
            const double x = l.cursorToX(from);
            const double right = l.cursorToX(from + count);
            painter.save();
            painter.setClipRect(QRectF(inner.left() + l.x() + std::min(x, right) - 1, inner.top() + l.y(),
                                       std::abs(right - x) + 2, l.height()),
                                Qt::IntersectClip);
            l.draw(&painter, inner.topLeft());
            painter.restore();
        }
        painter.restore();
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

extern "C" mlt_filter filter_pattistudio_callout_init(mlt_profile, mlt_service_type, const char *, char *)
{
    PattiRender::ensureApplication();
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "anchor_x", 0.42);
    mlt_properties_set_double(p, "anchor_y", 0.55);
    mlt_properties_set_double(p, "box_x", 0.58);
    mlt_properties_set_double(p, "box_y", 0.22);
    mlt_properties_set_double(p, "box_width", 0.3);
    mlt_properties_set_double(p, "box_height", 0.12);
    mlt_properties_set_int(p, "auto_size", 1);
    mlt_properties_set(p, "text", "Callout");
    mlt_properties_set(p, "font", "Segoe UI");
    mlt_properties_set_double(p, "font_size", 42);
    mlt_properties_set(p, "font_weight", "bold");
    mlt_properties_set(p, "align", "left");
    mlt_properties_set(p, "text_color", "#ffffffff");
    mlt_properties_set(p, "bg_color", "#ff141418");
    mlt_properties_set_double(p, "bg_opacity", 0.85);
    mlt_properties_set(p, "border_color", "#ffe01f3d");
    mlt_properties_set_double(p, "border_width", 3);
    mlt_properties_set_double(p, "corner_radius", 10);
    mlt_properties_set_double(p, "padding", 18);
    mlt_properties_set_double(p, "shadow", 40);
    mlt_properties_set_double(p, "glow", 0);
    mlt_properties_set(p, "glow_color", "#ffe01f3d");
    mlt_properties_set(p, "anchor_style", "ring");
    mlt_properties_set_double(p, "anchor_size", 26);
    mlt_properties_set(p, "anchor_color", "#ffe01f3d");
    mlt_properties_set_double(p, "anchor_opacity", 1);
    mlt_properties_set(p, "anchor_outline_color", "#ff000000");
    mlt_properties_set_double(p, "anchor_outline", 2);
    mlt_properties_set_double(p, "anchor_glow", 40);
    mlt_properties_set(p, "line_style", "elbow");
    mlt_properties_set(p, "line_style_dash", "solid");
    mlt_properties_set(p, "line_color", "#ffe01f3d");
    mlt_properties_set_double(p, "line_width", 4);
    mlt_properties_set_double(p, "line_opacity", 1);
    mlt_properties_set_double(p, "line_glow", 25);
    mlt_properties_set_double(p, "line_length", 100);
    mlt_properties_set_double(p, "line_dash_length", 3);
    mlt_properties_set_double(p, "line_dash_gap", 2);
    mlt_properties_set_double(p, "bend", 0.5);
    mlt_properties_set_double(p, "opacity", 1);
    mlt_properties_set_double(p, "anchor_in", 0.25);
    mlt_properties_set_double(p, "anchor_delay", 0);
    mlt_properties_set_double(p, "line_in", 0.35);
    mlt_properties_set_double(p, "line_delay", 0.2);
    mlt_properties_set_double(p, "box_in", 0.25);
    mlt_properties_set_double(p, "box_delay", 0.5);
    mlt_properties_set_double(p, "text_in", 0.4);
    mlt_properties_set_double(p, "text_delay", 0.7);
    mlt_properties_set_int(p, "out", 1);
    mlt_properties_set_double(p, "out_duration", 0.6);
    return filter;
}
