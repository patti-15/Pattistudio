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

#include "beatdetector.h"

#include <MltFrame.h>
#include <MltProducer.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace BeatDetector {

namespace {

constexpr double kPi = 3.14159265358979323846;

// Linear interpolation of v at a fractional index; 0 outside.
double at(const std::vector<double> &v, double x)
{
    if (x < 0.0)
        return 0.0;
    const auto i = static_cast<size_t>(x);
    if (i + 1 >= v.size())
        return i < v.size() ? v[i] : 0.0;
    const double t = x - i;
    return v[i] * (1.0 - t) + v[i + 1] * t;
}

// Best phase for a beat period (in envelope frames) and its score.
double bestPhase(const std::vector<double> &env, double period, double *phaseOut)
{
    double best = -1.0, bestPhase = 0.0;
    for (double phase = 0.0; phase < period; phase += 0.25) {
        double sum = 0.0;
        int n = 0;
        for (double x = phase; x < env.size(); x += period, ++n)
            sum += at(env, x);
        if (n > 0 && sum / n > best) {
            best = sum / n;
            bestPhase = phase;
        }
    }
    if (phaseOut)
        *phaseOut = bestPhase;
    return best;
}

} // namespace

Result analyze(const std::vector<float> &mono, int sampleRate)
{
    Result result;
    if (sampleRate <= 0 || mono.size() < size_t(sampleRate) * 3)
        return result;

    // 1. Onset strength: rise of log energy in low, mid and high bands.
    const int hop = std::max(64, int(std::lround(sampleRate * 0.0116)));
    const double envRate = double(sampleRate) / hop;
    const double aLow = std::exp(-2.0 * kPi * 200.0 / sampleRate);
    const double aHigh = std::exp(-2.0 * kPi * 2000.0 / sampleRate);
    double low = 0.0, lowHigh = 0.0;
    double eBand[3] = {0, 0, 0}, prev[3] = {0, 0, 0};
    std::vector<double> env;
    env.reserve(mono.size() / hop + 1);
    for (size_t i = 0; i < mono.size(); ++i) {
        const double x = mono[i];
        low = (1.0 - aLow) * x + aLow * low;
        lowHigh = (1.0 - aHigh) * x + aHigh * lowHigh;
        const double bands[3] = {low, lowHigh - low, x - lowHigh};
        for (int b = 0; b < 3; ++b)
            eBand[b] += bands[b] * bands[b];
        if ((i + 1) % hop == 0) {
            double onset = 0.0;
            for (int b = 0; b < 3; ++b) {
                const double level = std::log(1e-9 + eBand[b] / hop);
                if (!env.empty())
                    onset += std::max(0.0, level - prev[b]) * (b == 0 ? 1.5 : 1.0);
                prev[b] = level;
                eBand[b] = 0.0;
            }
            env.push_back(onset);
        }
    }
    // Remove the local mean (about 0.4 s), keep what stands out.
    {
        const int w = std::max(1, int(envRate * 0.2));
        std::vector<double> out(env.size());
        double sum = 0.0;
        std::vector<double> prefix(env.size() + 1, 0.0);
        for (size_t i = 0; i < env.size(); ++i)
            prefix[i + 1] = prefix[i] + env[i];
        for (size_t i = 0; i < env.size(); ++i) {
            const size_t a = i > size_t(w) ? i - w : 0;
            const size_t b = std::min(env.size(), i + w + 1);
            sum = (prefix[b] - prefix[a]) / double(b - a);
            out[i] = std::max(0.0, env[i] - sum);
        }
        env.swap(out);
    }
    double mean = 0.0;
    for (double v : env)
        mean += v;
    mean /= std::max<size_t>(1, env.size());
    if (mean <= 0.0)
        return result;

    // 2. Tempo: autocorrelation, summed over the first beat multiples, with
    // a mild preference for 90-140 BPM (where most music is).
    const int maxLag = int(envRate * 60.0 / 70.0 * 4) + 2;
    std::vector<double> ac(maxLag + 1, 0.0);
    for (int lag = 1; lag <= maxLag; ++lag) {
        double sum = 0.0;
        for (size_t i = 0; i + lag < env.size(); ++i)
            sum += env[i] * env[i + lag];
        ac[lag] = sum / double(env.size() - std::min<size_t>(lag, env.size() - 1));
    }
    double bestBpm = 0.0, bestScore = -1.0;
    for (double bpm = 70.0; bpm <= 180.0; bpm += 0.5) {
        const double period = envRate * 60.0 / bpm;
        double score = 0.0;
        for (int k = 1; k <= 4; ++k)
            score += at(ac, period * k) / k;
        const double octaves = std::log2(bpm / 118.0);
        score *= std::exp(-0.5 * octaves * octaves / (0.6 * 0.6));
        if (score > bestScore) {
            bestScore = score;
            bestBpm = bpm;
        }
    }
    if (bestBpm <= 0.0)
        return result;

    // 3. Refine the tempo and find the phase with a comb over the envelope.
    double phase = 0.0, combBest = -1.0;
    for (double bpm = bestBpm - 1.0; bpm <= bestBpm + 1.0; bpm += 0.05) {
        double ph = 0.0;
        const double score = bestPhase(env, envRate * 60.0 / bpm, &ph);
        if (score > combBest) {
            combBest = score;
            result.bpm = bpm;
            phase = ph;
        }
    }
    // An onset in hop i is a rise between hop i-1 and hop i.
    result.firstBeat = std::max(0.0, (phase - 0.5) / envRate);
    result.confidence = combBest / mean;
    result.bpm = std::round(result.bpm * 10.0) / 10.0;
    return result;
}

Result analyzeProducer(Mlt::Producer &producer, int start, int length, double fps)
{
    std::vector<float> mono;
    int sampleRate = 0;
    if (!producer.is_valid() || length <= 0 || fps <= 0.0)
        return Result();
    producer.seek(start);
    for (int i = 0; i < length; ++i) {
        std::unique_ptr<Mlt::Frame> frame(producer.get_frame());
        if (!frame || !frame->is_valid())
            break;
        mlt_audio_format format = mlt_audio_s16;
        int frequency = sampleRate > 0 ? sampleRate : 44100;
        int channels = 2;
        int samples = mlt_audio_calculate_frame_samples(fps, frequency, start + i);
        auto data = static_cast<const int16_t *>(
            frame->get_audio(format, frequency, channels, samples));
        if (sampleRate == 0)
            sampleRate = frequency;
        if (!data || format != mlt_audio_s16 || channels <= 0 || frequency != sampleRate) {
            mono.insert(mono.end(), std::max(0, samples), 0.0f);
            continue;
        }
        for (int s = 0; s < samples; ++s) {
            int sum = 0;
            for (int c = 0; c < channels; ++c)
                sum += data[s * channels + c];
            mono.push_back(float(sum) / (32768.0f * channels));
        }
    }
    return analyze(mono, sampleRate);
}

} // namespace BeatDetector
