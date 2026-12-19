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
    return style == "prismrush" || style == "arcwhip" || style == "focusbloom";
}

// u runs from 0 (rest) to 1 (cut) on either side. Keep the entire frame
// covered, including between linearly interpolated rectangle keys.
inline Pose pose(const QString &style, bool outgoing, double u)
{
    const double sign = outgoing ? 1.0 : -1.0;
    const double travel = u * u * u;
    const double arc = 4 * travel * (1 - travel);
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
