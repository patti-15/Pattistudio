// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: the shape of each keyframe easing, for the curve pictures in
// the Keyframes menus (Empatti brief: visual curve editor).
#ifndef EASINGCURVE_H
#define EASINGCURVE_H

#include <QString>

namespace EasingCurve {

// `kind` is the end of a Keyframes action name such as "EaseOutBoun",
// "EaseInOutCube", "Linear", "Hold" or "SmoothNatural". Returns the eased
// progress at t in [0, 1]: 0 at t = 0 and 1 at t = 1; back and elastic
// curves overshoot. Unknown kinds are linear.
double value(const QString &kind, double t);

} // namespace EasingCurve

#endif
