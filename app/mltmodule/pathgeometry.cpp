/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "pathgeometry.h"

#include <QStringList>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace PattiPath {

QVector<QPointF> parsePoints(const QString &text)
{
    QVector<QPointF> points;
    const auto pairs = text.split(';', Qt::SkipEmptyParts);
    points.reserve(pairs.size());
    for (const auto &pair : pairs) {
        const auto xy = pair.split(',');
        if (xy.size() != 2)
            continue;
        bool okX = false, okY = false;
        const double x = xy[0].trimmed().toDouble(&okX);
        const double y = xy[1].trimmed().toDouble(&okY);
        if (okX && okY && std::isfinite(x) && std::isfinite(y))
            points << QPointF(x, y);
    }
    return points;
}

QString formatPoints(const QVector<QPointF> &points)
{
    QStringList list;
    list.reserve(points.size());
    for (const auto &p : points)
        list << QString::number(p.x(), 'f', 5) + ',' + QString::number(p.y(), 'f', 5);
    return list.join(';');
}

QVector<QPointF> transform(const QVector<QPointF> &points, double width, double height,
                           double offsetX, double offsetY, double scale, double degrees)
{
    if (width <= 0 || height <= 0)
        return points;
    const double a = degrees * M_PI / 180.0, c = std::cos(a), s = std::sin(a);
    const QPointF centre(width / 2, height / 2);
    QVector<QPointF> out;
    out.reserve(points.size());
    for (const auto &n : points) {
        const QPointF v = (QPointF(n.x() * width, n.y() * height) - centre) * scale;
        const QPointF r(v.x() * c - v.y() * s, v.x() * s + v.y() * c);
        const QPointF q = centre + r + QPointF(offsetX * width, offsetY * height);
        out << QPointF(q.x() / width, q.y() / height);
    }
    return out;
}

static double distanceToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const double len2 = QPointF::dotProduct(ab, ab);
    double t = len2 > 0 ? QPointF::dotProduct(p - a, ab) / len2 : 0;
    t = std::clamp(t, 0.0, 1.0);
    const QPointF q = a + ab * t;
    return std::hypot(p.x() - q.x(), p.y() - q.y());
}

static void rdp(const QVector<QPointF> &in, int first, int last, double tolerance, QVector<bool> &keep)
{
    if (last <= first + 1)
        return;
    double worst = -1;
    int index = -1;
    for (int i = first + 1; i < last; ++i) {
        const double d = distanceToSegment(in[i], in[first], in[last]);
        if (d > worst) {
            worst = d;
            index = i;
        }
    }
    if (worst > tolerance) {
        keep[index] = true;
        rdp(in, first, index, tolerance, keep);
        rdp(in, index, last, tolerance, keep);
    }
}

QVector<QPointF> simplify(const QVector<QPointF> &points, double smoothing, double tolerance)
{
    if (points.size() < 3)
        return points;
    // Moving average: removes the hand's jitter, keeps the ends in place.
    QVector<QPointF> smooth = points;
    const int radius = qRound(std::clamp(smoothing, 0.0, 1.0) * 6);
    if (radius > 0) {
        for (int i = 1; i < points.size() - 1; ++i) {
            QPointF sum;
            int n = 0;
            for (int k = i - radius; k <= i + radius; ++k) {
                if (k < 0 || k >= points.size())
                    continue;
                sum += points[k];
                ++n;
            }
            smooth[i] = sum / n;
        }
    }
    QVector<bool> keep(smooth.size(), false);
    keep.first() = keep.last() = true;
    rdp(smooth, 0, smooth.size() - 1, std::max(tolerance, 1e-6), keep);
    QVector<QPointF> out;
    for (int i = 0; i < smooth.size(); ++i)
        if (keep[i])
            out << smooth[i];
    return out;
}

QPainterPath buildPath(const QVector<QPointF> &normalized, bool curved, double width, double height)
{
    QPainterPath path;
    if (normalized.isEmpty())
        return path;
    QVector<QPointF> p;
    p.reserve(normalized.size());
    for (const auto &n : normalized)
        p << QPointF(n.x() * width, n.y() * height);
    path.moveTo(p.first());
    if (!curved || p.size() < 3) {
        for (int i = 1; i < p.size(); ++i)
            path.lineTo(p[i]);
        return path;
    }
    // Centripetal Catmull-Rom (alpha 0.5) as cubic Beziers: no loops or
    // overshoot when points are unevenly spaced.
    auto knot = [](const QPointF &a, const QPointF &b) {
        return std::max(std::pow(std::hypot(b.x() - a.x(), b.y() - a.y()), 0.5), 1e-4);
    };
    for (int i = 0; i < p.size() - 1; ++i) {
        const QPointF p0 = i > 0 ? p[i - 1] : p[i] * 2 - p[i + 1];
        const QPointF p1 = p[i], p2 = p[i + 1];
        const QPointF p3 = i + 2 < p.size() ? p[i + 2] : p[i + 1] * 2 - p[i];
        const double d1 = knot(p0, p1), d2 = knot(p1, p2), d3 = knot(p2, p3);
        // Tangents of the non-uniform Catmull-Rom, scaled to the segment.
        const QPointF m1 = ((p1 - p0) / d1 - (p2 - p0) / (d1 + d2) + (p2 - p1) / d2) * d2;
        const QPointF m2 = ((p2 - p1) / d2 - (p3 - p1) / (d2 + d3) + (p3 - p2) / d3) * d2;
        path.cubicTo(p1 + m1 / 3, p2 - m2 / 3, p2);
    }
    return path;
}

Polyline::Polyline(const QPainterPath &path)
{
    if (path.elementCount() < 2)
        return;
    // Sample every ~2 px of curve; straight lines keep their corners.
    const double approx = std::max(path.length(), 1.0);
    const int samples = std::clamp(int(approx / 2), 16, 8000);
    const auto polys = path.toSubpathPolygons();
    bool straight = true;
    for (int i = 0; i < path.elementCount(); ++i)
        if (path.elementAt(i).type == QPainterPath::CurveToElement)
            straight = false;
    if (straight && !polys.isEmpty()) {
        m_points = QVector<QPointF>(polys.first().begin(), polys.first().end());
    } else {
        m_points.reserve(samples + 1);
        for (int i = 0; i <= samples; ++i)
            m_points << path.pointAtPercent(double(i) / samples);
        // pointAtPercent is not arc-length exact on Beziers: the cumulative
        // lengths below are, which is what the reveal uses.
    }
    m_lengths.reserve(m_points.size());
    m_lengths << 0;
    for (int i = 1; i < m_points.size(); ++i) {
        const QPointF d = m_points[i] - m_points[i - 1];
        m_total += std::hypot(d.x(), d.y());
        m_lengths << m_total;
    }
}

QPointF Polyline::pointAt(double d) const
{
    if (m_points.isEmpty())
        return {};
    if (d <= 0)
        return m_points.first();
    if (d >= m_total)
        return m_points.last();
    const auto it = std::lower_bound(m_lengths.begin(), m_lengths.end(), d);
    const int i = std::max(1, int(it - m_lengths.begin()));
    const double seg = m_lengths[i] - m_lengths[i - 1];
    const double t = seg > 0 ? (d - m_lengths[i - 1]) / seg : 0;
    return m_points[i - 1] + (m_points[i] - m_points[i - 1]) * t;
}

double Polyline::angleAt(double d, double span) const
{
    if (isEmpty())
        return 0;
    const QPointF a = pointAt(d - span), b = pointAt(d);
    QPointF v = b - a;
    if (std::hypot(v.x(), v.y()) < 1e-6) {
        v = pointAt(d + span) - b;
        if (std::hypot(v.x(), v.y()) < 1e-6)
            v = m_points.last() - m_points.first();
    }
    return std::atan2(v.y(), v.x());
}

QPainterPath Polyline::subPath(double from, double to) const
{
    QPainterPath out;
    if (isEmpty() || to <= from)
        return out;
    from = std::clamp(from, 0.0, m_total);
    to = std::clamp(to, 0.0, m_total);
    out.moveTo(pointAt(from));
    for (int i = 0; i < m_points.size(); ++i)
        if (m_lengths[i] > from && m_lengths[i] < to)
            out.lineTo(m_points[i]);
    out.lineTo(pointAt(to));
    return out;
}

double ease(const QString &name, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    if (name == QLatin1String("ease_in"))
        return t * t * t;
    if (name == QLatin1String("ease_out"))
        return 1 - std::pow(1 - t, 3);
    if (name == QLatin1String("ease_in_out"))
        return t < 0.5 ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3) / 2;
    return t;
}

} // namespace PattiPath
