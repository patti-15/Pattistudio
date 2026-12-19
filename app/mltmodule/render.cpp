/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "render.h"
#include "pathgeometry.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPainterPathStroker>
#include <QPen>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace PattiRender {

QColor color(mlt_properties p, const char *name, const QColor &fallback)
{
    const char *text = mlt_properties_get(p, name);
    if (!text || !*text)
        return fallback;
    const mlt_color c = mlt_properties_get_color(p, name);
    return QColor(c.r, c.g, c.b, c.a);
}

bool ensureApplication()
{
    if (QCoreApplication::instance())
        return true;
#if defined(Q_OS_UNIX) && !defined(Q_OS_MAC)
    if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY") && !getenv("QT_QPA_PLATFORM"))
        setenv("QT_QPA_PLATFORM", "offscreen", 1);
#endif
    static int argc = 1;
    static char name[] = "melt";
    static char *argv[] = {name, nullptr};
    new QGuiApplication(argc, argv);
    return QCoreApplication::instance() != nullptr;
}

static void boxPass(QImage &image, int radius, bool horizontal)
{
    const int w = image.width(), h = image.height();
    const int outer = horizontal ? h : w, inner = horizontal ? w : h;
    QVector<quint32> line(inner);
    for (int o = 0; o < outer; ++o) {
        auto at = [&](int i) -> quint32 & {
            return horizontal ? reinterpret_cast<quint32 *>(image.scanLine(o))[i]
                              : reinterpret_cast<quint32 *>(image.scanLine(i))[o];
        };
        for (int i = 0; i < inner; ++i)
            line[i] = at(i);
        int sum[4] = {0, 0, 0, 0};
        const int window = 2 * radius + 1;
        for (int i = -radius; i <= radius; ++i) {
            const quint32 v = line[std::clamp(i, 0, inner - 1)];
            for (int c = 0; c < 4; ++c)
                sum[c] += (v >> (c * 8)) & 0xff;
        }
        for (int i = 0; i < inner; ++i) {
            quint32 out = 0;
            for (int c = 0; c < 4; ++c)
                out |= quint32(sum[c] / window) << (c * 8);
            at(i) = out;
            const quint32 add = line[std::min(i + radius + 1, inner - 1)];
            const quint32 sub = line[std::max(i - radius, 0)];
            for (int c = 0; c < 4; ++c)
                sum[c] += int((add >> (c * 8)) & 0xff) - int((sub >> (c * 8)) & 0xff);
        }
    }
}

void blur(QImage &image, int radius)
{
    if (radius < 1 || image.isNull())
        return;
    if (image.format() != QImage::Format_ARGB32_Premultiplied)
        image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int r = std::max(1, radius / 2);
    for (int pass = 0; pass < 3; ++pass) {
        boxPass(image, r, true);
        boxPass(image, r, false);
    }
}

Stroke Stroke::fromProperties(mlt_properties p, mlt_position pos, mlt_position len, double scale,
                              const char *prefix)
{
    auto key = [prefix](const char *name) { return std::string(prefix) + name; };
    Stroke s;
    s.color = PattiRender::color(p, key("color").c_str(), s.color);
    s.width = std::max(0.5, mlt_properties_anim_get_double(p, key("width").c_str(), pos, len) * scale);
    if (const char *style = mlt_properties_get(p, key("style").c_str()))
        s.style = QString::fromUtf8(style);
    s.dashLength = std::max(0.1, mlt_properties_get_double(p, key("dash_length").c_str()));
    s.dashGap = std::max(0.1, mlt_properties_get_double(p, key("dash_gap").c_str()));
    s.glow = std::clamp(mlt_properties_get_double(p, key("glow").c_str()), 0.0, 100.0);
    s.glowColor = PattiRender::color(p, key("glow_color").c_str(), s.color);
    s.outlineColor = PattiRender::color(p, key("outline_color").c_str(), s.outlineColor);
    s.outlineWidth = std::max(0.0, mlt_properties_anim_get_double(p, key("outline_width").c_str(), pos, len) * scale);
    s.softness = std::clamp(mlt_properties_get_double(p, key("softness").c_str()), 0.0, 100.0);
    s.arrowColor = PattiRender::color(p, key("arrow_color").c_str(), QColor());
    s.arrowSize = std::max(1.0, mlt_properties_get_double(p, key("arrow_size").c_str()) * scale);
    if (const char *style = mlt_properties_get(p, key("arrow_style").c_str()))
        s.arrowStyle = QString::fromUtf8(style);
    return s;
}

QPainterPath arrowHead(const QPointF &tip, double angle, double length, const QString &style)
{
    const double half = length * 0.55;
    const QPointF dir(std::cos(angle), std::sin(angle));
    const QPointF normal(-dir.y(), dir.x());
    const QPointF base = tip - dir * length;
    QPainterPath head;
    if (style == QLatin1String("chevron")) {
        const QPointF notch = tip - dir * (length * 0.55);
        head.moveTo(tip);
        head.lineTo(base + normal * half);
        head.lineTo(notch);
        head.lineTo(base - normal * half);
    } else if (style == QLatin1String("circle")) {
        head.addEllipse(tip - dir * (length / 2), length / 2, length / 2);
        return head;
    } else {
        head.moveTo(tip);
        head.lineTo(base + normal * half);
        head.lineTo(base - normal * half);
    }
    head.closeSubpath();
    return head;
}

static QPen pen(const Stroke &s, double width, const QColor &c)
{
    QPen p(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    // Dash sizes are in widths of the line itself; Qt counts them in widths
    // of this pen, so the outline's dashes line up with the line's.
    const double k = s.width / std::max(width, 0.01);
    if (s.style == QLatin1String("dashed")) {
        p.setCapStyle(Qt::FlatCap);
        p.setDashPattern({s.dashLength * k, s.dashGap * k});
    } else if (s.style == QLatin1String("dotted")) {
        // Round dots: a very short dash with round caps.
        p.setDashPattern({0.01, (1 + std::max(0.2, s.dashGap)) * k});
    }
    return p;
}

void drawStroke(QPainter &painter, const QSize &size, const QPainterPath &path,
                const QPainterPath &head, const Stroke &s)
{
    if (s.alpha <= 0)
        return;
    const QColor headColor = s.arrowColor.isValid() ? s.arrowColor : s.color;
    // Glow: a wide, blurred copy at a quarter size behind everything.
    if (s.glow > 0) {
        const double k = 0.25;
        QImage glow(std::max(1, int(size.width() * k)), std::max(1, int(size.height() * k)),
                    QImage::Format_ARGB32_Premultiplied);
        glow.fill(Qt::transparent);
        {
            QPainter g(&glow);
            g.setRenderHint(QPainter::Antialiasing);
            g.scale(k, k);
            const double w = s.width * (1.6 + s.glow / 40.0);
            QPen gp(s.glowColor, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            g.strokePath(path, gp);
            if (!head.isEmpty()) {
                g.strokePath(head, gp);
                g.fillPath(head, s.glowColor);
            }
        }
        blur(glow, std::max(1, int(s.width * k * (0.6 + s.glow / 35.0))));
        painter.save();
        painter.setOpacity(s.alpha * std::min(1.0, 0.35 + s.glow / 100.0));
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(QRectF(QPointF(0, 0), QSizeF(size)), glow);
        painter.restore();
    }

    auto drawLine = [&](QPainter &target) {
        if (s.outlineWidth > 0) {
            target.strokePath(path, pen(s, s.width + 2 * s.outlineWidth, s.outlineColor));
            if (!head.isEmpty()) {
                QPen hp(s.outlineColor, 2 * s.outlineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                target.strokePath(head, hp);
            }
        }
        target.strokePath(path, pen(s, s.width, s.color));
        if (!head.isEmpty()) {
            target.fillPath(head, headColor);
            if (head.elementCount() > 0) {
                QPen hp(headColor, std::max(1.0, s.width * 0.25), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                target.strokePath(head, hp);
            }
        }
    };

    if (s.softness > 0) {
        // Soft edges: the line on its own layer, lightly blurred.
        const QRectF bounds = path.boundingRect().united(head.boundingRect())
                                  .adjusted(-s.width * 4, -s.width * 4, s.width * 4, s.width * 4)
                                  .intersected(QRectF(QPointF(0, 0), QSizeF(size)));
        if (bounds.isEmpty())
            return;
        const QRect area = bounds.toAlignedRect();
        QImage layer(area.size(), QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        {
            QPainter l(&layer);
            l.setRenderHint(QPainter::Antialiasing);
            l.translate(-area.topLeft());
            drawLine(l);
        }
        blur(layer, std::max(1, int(s.width * s.softness / 100.0)));
        painter.save();
        painter.setOpacity(s.alpha);
        painter.drawImage(area.topLeft(), layer);
        painter.restore();
        return;
    }
    painter.save();
    painter.setOpacity(s.alpha);
    if (s.alpha < 1) {
        // Overlapping outline and line must not show through each other.
        const QRectF bounds = path.boundingRect().united(head.boundingRect())
                                  .adjusted(-s.width * 2 - s.outlineWidth * 2, -s.width * 2 - s.outlineWidth * 2,
                                            s.width * 2 + s.outlineWidth * 2, s.width * 2 + s.outlineWidth * 2)
                                  .intersected(QRectF(QPointF(0, 0), QSizeF(size)));
        if (!bounds.isEmpty()) {
            const QRect area = bounds.toAlignedRect();
            QImage layer(area.size(), QImage::Format_ARGB32_Premultiplied);
            layer.fill(Qt::transparent);
            {
                QPainter l(&layer);
                l.setRenderHint(QPainter::Antialiasing);
                l.translate(-area.topLeft());
                drawLine(l);
            }
            painter.drawImage(area.topLeft(), layer);
        }
    } else {
        drawLine(painter);
    }
    painter.restore();
}

} // namespace PattiRender
