/*
 * Copyright (c) 2026 Patti'studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef FRAMEEFFECT_H
#define FRAMEEFFECT_H

#include <QString>

namespace Mlt {
class Producer;
class Service;
}

// Patti'studio: animated frames (Neon / Electric Border, Electric / Neon
// Outline) either as an effect of one clip, drawn round that clip (a
// "watermark" filter that plays the looping Lottie over it), or as their own
// layer over the whole video. Keys: "overlay:<lottie path>" or
// "outline:<style key>" (see AnimatedOutline::presets()).
namespace FrameEffect {

extern const char *kMime;    ///< drag format carrying a key
extern const char *kFilterId; ///< shotcut:filter of the clip effect

/// The Lottie file for `key` drawn round `clip` (an outline follows a
/// picture's transparent edge, or the frame's edge for a video). Empty with
/// `error` set when it cannot be made.
QString lottieForClip(const QString &key, Mlt::Producer &clip, QString *error);

/// The Lottie file for `key` as its own layer over the whole video.
QString lottieForLayer(const QString &key);

/// Filter clipboard XML that adds the frame `lottiePath` to a clip.
/// With `withTransform`, a Size, Position & Rotate filter follows the frame,
/// so the clip's own picture (not the screen) is what the frame goes round
/// and the frame moves and scales with the picture.
QString filterXml(const QString &lottiePath, const QString &name, bool withTransform = false);

/// Whether this filter places or reshapes the picture (Size, Position &
/// Rotate, motion presets, Basic 3D); a frame goes before these.
bool movesPicture(Mlt::Service &filter);

/// The display name of `key`.
QString nameOf(const QString &key);

} // namespace FrameEffect

#endif // FRAMEEFFECT_H
