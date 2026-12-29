// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: one motion path for the timeline and the lightweight card preview.
#pragma once

#include <QString>
#include <cmath>

namespace CinematicMotion {
struct Pose {
    double zoom;
    double x, y; // offsets in percent of the frame
    double sigma;
    double light;
    double split;
};

inline bool supports(const QString &style)
{
    return style == "prismrush" || style == "arcwhip" || style == "focusbloom"
           || style == "skyfall" || style == "eclipse" || style == "echopunch";
}

// Patti'studio: directional blur stays on the axis of travel.
inline double verticalRatio(const QString &style)
{
    if (style == "skyfall")
        return 6.0;
    return style == "arcwhip" || style == "eclipse" ? 0.18 : 1.0;
}

inline bool hasSplit(const QString &style)
{
    return style == "prismrush" || style == "echopunch";
}

// u runs from 0 (rest) to 1 (cut) on either side. Keep the entire frame
// covered, including between linearly interpolated rectangle keys.
inline Pose pose(const QString &style, bool outgoing, double u)
{
    const double sign = outgoing ? 1.0 : -1.0;
    const double travel = u * u * u;
    const double arc = 4 * travel * (1 - travel);
    // Patti'studio: vertical dive, a dark lens pass and a two-beat impact.
    if (style == "skyfall") {
        return {1 + .76 * travel + .09 * arc, sign * 3 * arc, sign * 34 * travel,
                2.6 * travel, 1 + .28 * travel * travel, 0};
    }
    if (style == "eclipse") {
        const double sweep = u * u * (3 - 2 * u);
        return {1 + .41 * sweep, sign * 16 * sweep, -sign * 2 * arc,
                10 * sweep * sweep, 1 - .94 * sweep * sweep, 0};
    }
    if (style == "echopunch") {
        const double kick = std::sin(3.141592653589793 * u);
        const double echo = kick * kick * kick * kick;
        return {1 + .44 * travel + .32 * echo, sign * 5 * echo, -sign * 3 * travel,
                4 * travel + 2 * echo, 1 + .33 * travel + .16 * echo,
                sign * (.047 * travel - .034 * echo)};
    }
    if (style == "arcwhip") {
        return {1 + 0.64 * travel + 0.16 * arc, -sign * 30 * travel,
                sign * 6 * arc, 13 * travel, 1 + 0.17 * travel, 0};
    }
    if (style == "prismrush") {
        const double surge = travel * u;
        return {1 + (outgoing ? 0.65 : 0.48) * travel + 0.055 * arc,
                sign * 4 * travel, -sign * 2 * travel,
                5 * surge, 1 + 0.38 * surge, sign * 0.067 * surge};
    }
    // The focus softens before the light peaks, then recovers more gradually.
    const double focus = u * u * (3 - 2 * u);
    return {1 + 0.16 * focus, 0, sign * 3 * focus, 16 * focus * focus,
            1 + 0.85 * travel * travel, 0};
}
} // namespace CinematicMotion
