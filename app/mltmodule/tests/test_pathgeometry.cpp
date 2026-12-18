// Copyright (c) 2026 Patti'studio
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Animated Path geometry: the reveal moves at an even speed whatever the
// spacing of the points, curves pass through every point, freehand input
// is simplified, and the arrow's direction turns smoothly.
#include "../pathgeometry.h"

#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

int main()
{
    using namespace PattiPath;
    // Uneven spacing: a short first leg, a long second one.
    const auto pts = parsePoints("0,0;0.1,0;1,0");
    check(pts.size() == 3, "parse three points");
    check(parsePoints("0,0;bad;1").size() == 1, "bad pairs are skipped");
    Polyline line(buildPath(pts, false, 1000, 1000));
    check(std::abs(line.length() - 1000) < 0.5, "straight length is the sum of the legs");
    // Half way along the length is x = 500 even though the middle point is at 100.
    check(std::abs(line.pointAt(500).x() - 500) < 0.5, "even speed along unevenly spaced points");
    check(std::abs(line.subPath(0, 250).length() - 250) < 0.5, "sub path has the asked length");

    const auto zig = parsePoints("0.1,0.5;0.3,0.2;0.5,0.8;0.7,0.2;0.9,0.5");
    const QPainterPath curve = buildPath(zig, true, 1920, 1080);
    Polyline c(curve);
    bool through = true;
    for (const auto &p : zig) {
        double best = 1e9;
        for (double d = 0; d <= c.length(); d += 1) {
            const QPointF q = c.pointAt(d);
            best = std::min(best, std::hypot(q.x() - p.x() * 1920, q.y() - p.y() * 1080));
        }
        through = through && best < 2.5;
    }
    check(through, "curve passes through every point");
    // Even speed on the curve: equal distance steps give equal chord steps.
    double minStep = 1e9, maxStep = 0;
    for (double d = 10; d < c.length(); d += 10) {
        const QPointF a = c.pointAt(d - 10), b = c.pointAt(d);
        const double s = std::hypot(b.x() - a.x(), b.y() - a.y());
        minStep = std::min(minStep, s);
        maxStep = std::max(maxStep, s);
    }
    check(maxStep <= 10.01 && minStep > 9.0, "curve reveal speed is even");
    // Arrow direction: no jumps bigger than 25 degrees per 10 px along the curve.
    double worst = 0, prev = c.angleAt(0, 20);
    for (double d = 10; d < c.length(); d += 10) {
        const double a = c.angleAt(d, 20);
        double delta = std::abs(a - prev);
        if (delta > M_PI)
            delta = 2 * M_PI - delta;
        worst = std::max(worst, delta);
        prev = a;
    }
    check(worst < 25 * M_PI / 180, "arrow turns smoothly round the curve");

    // Freehand: a jittery line along y = 0.5 simplifies to a few points.
    QVector<QPointF> hand;
    for (int i = 0; i <= 200; ++i)
        hand << QPointF(i / 200.0, 0.5 + ((i % 2) ? 0.003 : -0.003));
    const auto simple = simplify(hand, 0.5, 0.01);
    check(simple.size() <= 4 && simple.first() == hand.first() && simple.last() == hand.last(),
          "freehand jitter is smoothed and simplified");
    check(formatPoints(parsePoints("0.25,0.75")) == "0.25000,0.75000", "points round trip");

    check(std::abs(ease("ease_in_out", 0.5) - 0.5) < 1e-9 && ease("linear", 2) == 1, "easing");
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
