/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: helpers shared by the atmosphere filters (Fog Drift,
 * Particles, Color Light, Side Fade, Rune Circle).
 */
#ifndef PATTISTUDIO_ATMOS_H
#define PATTISTUDIO_ATMOS_H

extern "C" {
#include <framework/mlt.h>
}

#include <QImage>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Atmos {

// M_PI is not declared by every Windows toolchain's <cmath>.
constexpr double kPi = 3.14159265358979323846;


/// An animatable number, or `fallback` when the property is not set.
inline double anim(mlt_properties p, const char *name, mlt_position pos, mlt_position len, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_anim_get_double(p, name, pos, len) : fallback;
}

/// A plain number, or `fallback` when the property is not set.
inline double num(mlt_properties p, const char *name, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_get_double(p, name) : fallback;
}

/// A colour, or `fallback` (0xRRGGBB) when the property is not set.
inline mlt_color color(mlt_properties p, const char *name, uint32_t fallback)
{
    const char *v = mlt_properties_get(p, name);
    if (v && *v)
        return mlt_properties_get_color(p, name);
    mlt_color c;
    c.r = (fallback >> 16) & 0xff;
    c.g = (fallback >> 8) & 0xff;
    c.b = fallback & 0xff;
    c.a = 0xff;
    return c;
}

/// Seconds into the clip: the look of a frame depends only on its own time,
/// so scrubbing and exporting always give the same picture.
inline double seconds(mlt_filter filter, mlt_frame frame)
{
    mlt_profile profile = mlt_service_profile(MLT_FILTER_SERVICE(filter));
    const double fps = profile ? mlt_profile_fps(profile) : 25.0;
    return double(mlt_frame_get_position(frame)) / std::max(1.0, fps);
}

/// A repeatable random number in [0, 1) for an integer key.
inline double rand01(uint32_t key)
{
    key ^= key >> 16;
    key *= 0x7feb352du;
    key ^= key >> 15;
    key *= 0x846ca68bu;
    key ^= key >> 16;
    return double(key & 0xffffff) / double(0x1000000);
}

inline double hash2(int x, int y)
{
    unsigned h = unsigned(x) * 374761393u + unsigned(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return double((h ^ (h >> 16)) & 0xffff) / 65535.0;
}

/// Smooth gradient (Perlin) noise, about 0..1. Gradient noise has no
/// grid-aligned plateaus, so fog built from it never shows square blocks.
inline double noise(double x, double y)
{
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    const double fx = x - ix, fy = y - iy;
    // Sixteen evenly spread gradient directions.
    static const double gc[16] = {1, 0.92388, 0.70711, 0.38268, 0, -0.38268, -0.70711, -0.92388,
                                  -1, -0.92388, -0.70711, -0.38268, 0, 0.38268, 0.70711, 0.92388};
    auto grad = [](int gx, int gy, double dx, double dy) {
        unsigned h = unsigned(gx) * 374761393u + unsigned(gy) * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        const int i = int((h ^ (h >> 16)) & 15u);
        return gc[i] * dx + gc[(i + 4) & 15] * dy;
    };
    const double u = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
    const double v = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
    const double n00 = grad(ix, iy, fx, fy), n10 = grad(ix + 1, iy, fx - 1, fy);
    const double n01 = grad(ix, iy + 1, fx, fy - 1), n11 = grad(ix + 1, iy + 1, fx - 1, fy - 1);
    const double nx0 = n00 + (n10 - n00) * u, nx1 = n01 + (n11 - n01) * u;
    return std::clamp(0.5 + 0.75 * (nx0 + (nx1 - nx0) * v), 0.0, 1.0);
}

/// Fractal noise (octaves of value noise, each turned a little), 0..1.
inline double fbm(double x, double y, int octaves)
{
    double sum = 0, amp = 0.5, norm = 0;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * noise(x, y);
        norm += amp;
        const double nx = x * 1.6 - y * 1.2 + 17.3, ny = x * 1.2 + y * 1.6 - 9.1;
        x = nx;
        y = ny;
        amp *= 0.5;
    }
    return sum / norm;
}

inline double smoothstep(double a, double b, double x)
{
    if (a == b)
        return x < a ? 0.0 : 1.0;
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

/// Ordered dither in [-0.5, 0.5): smooth gradients without banding.
inline float dither(int x, int y)
{
    static const int m[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    return (float(m[(y & 3) * 4 + (x & 3)]) + 0.5f) / 16.f - 0.5f;
}

/// Adds a premultiplied ARGB32 light layer, drawn with its top left at
/// (ox, oy), onto a straight-alpha RGBA frame (opaque or not). With `over`
/// the layer is laid on top instead (keeps its colour on bright pictures).
void addLight(uint8_t *rgba, int width, int height, const QImage &layer, int ox, int oy, double opacity,
              bool over = false);

/// The same for a layer stored at 1/`factor` size (a soft halo): it is
/// stretched smoothly over (ox, oy, layer size x factor) while being added.
void addLightScaled(uint8_t *rgba, int width, int height, const QImage &small, int factor, int ox, int oy,
                    double opacity, bool over = false);

} // namespace Atmos

#endif
