/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio Gaming Toolkit: stroke drawing shared by Animated Path and
 * Callout (glow, outline, dashes, soft edges, arrow heads).
 */
#ifndef PATTISTUDIO_RENDER_H
#define PATTISTUDIO_RENDER_H

extern "C" {
#include <framework/mlt.h>
}

#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QString>

namespace PattiRender {

QColor color(mlt_properties p, const char *name, const QColor &fallback);

/// Text needs a Qt application (fonts); melt has none until a Qt service
/// makes one. Creates it the way MLT's qt module does.
bool ensureApplication();

/// Blurs a premultiplied image in place (three box passes ~ Gaussian).
void blur(QImage &image, int radius);

struct Stroke
{
    QColor color{224, 32, 42};
    double width = 10;        ///< pixels at this frame size
    QString style = "solid";  ///< solid, dashed, dotted
    double dashLength = 3;    ///< in stroke widths
    double dashGap = 2;
    double glow = 0;          ///< 0..100
    QColor glowColor{255, 48, 64};
    QColor outlineColor{0, 0, 0};
    double outlineWidth = 0;  ///< pixels at this frame size
    double softness = 0;      ///< 0..100
    QColor arrowColor;        ///< invalid = the stroke colour
    double arrowSize = 30;
    QString arrowStyle = "triangle";
    double alpha = 1;

    /// Reads the stroke properties (width and outline animatable); sizes are
    /// given for the profile and multiplied by `scale` for this frame.
    static Stroke fromProperties(mlt_properties p, mlt_position pos, mlt_position len, double scale,
                                 const char *prefix = "");
};

/// An arrow head with its point at `tip`, pointing along `angle`.
QPainterPath arrowHead(const QPointF &tip, double angle, double length, const QString &style);

/// Glow, outline and the line itself (plus an optional filled `head`).
void drawStroke(QPainter &painter, const QSize &size, const QPainterPath &path,
                const QPainterPath &head, const Stroke &stroke);

} // namespace PattiRender

#endif
