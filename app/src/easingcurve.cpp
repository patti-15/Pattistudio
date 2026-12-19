// SPDX-License-Identifier: GPL-3.0-or-later
#include "easingcurve.h"

#include <QtMath>

namespace {

// Ease-in shapes; the out and in/out shapes are made from them.
double easeIn(const QString &shape, double t)
{
    if (shape == "Sinu")
        return 1.0 - qCos(t * M_PI / 2.0);
    if (shape == "Quad")
        return t * t;
    if (shape == "Cube")
        return t * t * t;
    if (shape == "Quart")
        return t * t * t * t;
    if (shape == "Quint")
        return t * t * t * t * t;
    if (shape == "Expo")
        return t <= 0.0 ? 0.0 : qPow(2.0, 10.0 * t - 10.0);
    if (shape == "Circ")
        return 1.0 - qSqrt(qMax(0.0, 1.0 - t * t));
    if (shape == "Back") {
        const double c1 = 1.70158, c3 = c1 + 1.0;
        return c3 * t * t * t - c1 * t * t;
    }
    if (shape == "Elas") {
        if (t <= 0.0 || t >= 1.0)
            return t <= 0.0 ? 0.0 : 1.0;
        const double c4 = 2.0 * M_PI / 3.0;
        return -qPow(2.0, 10.0 * t - 10.0) * qSin((t * 10.0 - 10.75) * c4);
    }
    if (shape == "Boun") {
        // Bounce in is bounce out played backwards.
        double u = 1.0 - t;
        const double n1 = 7.5625, d1 = 2.75;
        double out;
        if (u < 1.0 / d1) {
            out = n1 * u * u;
        } else if (u < 2.0 / d1) {
            u -= 1.5 / d1;
            out = n1 * u * u + 0.75;
        } else if (u < 2.5 / d1) {
            u -= 2.25 / d1;
            out = n1 * u * u + 0.9375;
        } else {
            u -= 2.625 / d1;
            out = n1 * u * u + 0.984375;
        }
        return 1.0 - out;
    }
    return t;
}

} // namespace

double EasingCurve::value(const QString &kind, double t)
{
    t = qBound(0.0, t, 1.0);
    if (kind == "Hold")
        return t < 1.0 ? 0.0 : 1.0;
    if (kind == "SmoothNatural" || kind == "Smooth")
        return t * t * (3.0 - 2.0 * t); // a picture of an S curve
    if (kind.startsWith("EaseInOut")) {
        const QString shape = kind.mid(9);
        return t < 0.5 ? easeIn(shape, 2.0 * t) / 2.0
                       : 1.0 - easeIn(shape, 2.0 - 2.0 * t) / 2.0;
    }
    if (kind.startsWith("EaseOut"))
        return 1.0 - easeIn(kind.mid(7), 1.0 - t);
    if (kind.startsWith("EaseIn"))
        return easeIn(kind.mid(6), t);
    return t;
}
