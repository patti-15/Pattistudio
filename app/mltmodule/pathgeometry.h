/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio Gaming Toolkit: the geometry shared by the Animated Path and
 * Callout filters. Points are normalized (0..1 of the frame), so the same
 * data draws sharp at any preview or export resolution.
 */
#ifndef PATTISTUDIO_PATHGEOMETRY_H
#define PATTISTUDIO_PATHGEOMETRY_H

#include <QPainterPath>
#include <QPointF>
#include <QString>
#include <QVector>

#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace PattiPath {

/// "x,y;x,y;..." (normalized) -> points. Bad pairs are skipped.
QVector<QPointF> parsePoints(const QString &text);
QString formatPoints(const QVector<QPointF> &points);

/// Moves, scales (round the frame centre) and rotates (degrees) normalized
/// points in pixel space, so rotation keeps the frame's aspect.
QVector<QPointF> transform(const QVector<QPointF> &points, double width, double height,
                           double offsetX, double offsetY, double scale, double degrees);

/// Freehand input -> fewer, smoother points: a moving average of
/// `smoothing` (0..1) strength, then Ramer-Douglas-Peucker with `tolerance`
/// (normalized units).
QVector<QPointF> simplify(const QVector<QPointF> &points, double smoothing, double tolerance);

/// The route in frame pixels: straight segments or a centripetal
/// Catmull-Rom curve through every point.
QPainterPath buildPath(const QVector<QPointF> &points, bool curved, double width, double height);

/// A polyline sampled along a path, with the distance travelled at each
/// vertex, so a reveal moves at the same speed along the whole route
/// however far apart the points were placed.
class Polyline
{
public:
    explicit Polyline(const QPainterPath &path);
    double length() const { return m_total; }
    bool isEmpty() const { return m_points.size() < 2; }
    /// The point at distance `d` from the start.
    QPointF pointAt(double d) const;
    /// The direction (radians) at distance `d`, averaged over `span` pixels
    /// so an arrow turns smoothly round curves and sharp corners.
    double angleAt(double d, double span) const;
    /// The part of the route between distances `from` and `to`.
    QPainterPath subPath(double from, double to) const;

private:
    QVector<QPointF> m_points;
    QVector<double> m_lengths;
    double m_total = 0;
};

/// Easing for the reveal: "linear", "ease_in", "ease_out", "ease_in_out".
double ease(const QString &name, double t);

} // namespace PattiPath

#endif
