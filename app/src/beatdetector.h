/*
 * Copyright (c) 2026 Patti'studio contributors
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

#ifndef BEATDETECTOR_H
#define BEATDETECTOR_H

#include <vector>

namespace Mlt {
class Producer;
}

// Finds the tempo and the first beat of music, for beat-synced effects.
// Onset strength from three frequency bands, tempo from a comb over the
// autocorrelation (70-180 BPM), then the beat phase that lines up best.
namespace BeatDetector {

struct Result
{
    double bpm{0.0};
    double firstBeat{0.0}; ///< seconds from the start of the analysed audio
    double confidence{0.0}; ///< roughly 1 = no beat, 2+ = a clear beat
    bool valid() const { return bpm > 0.0; }
};

Result analyze(const std::vector<float> &mono, int sampleRate);

/// Reads the audio of frames [start, start + length) of the producer (which is
/// moved; pass a copy that is not playing) and analyzes it.
Result analyzeProducer(Mlt::Producer &producer, int start, int length, double fps);

} // namespace BeatDetector

#endif // BEATDETECTOR_H
