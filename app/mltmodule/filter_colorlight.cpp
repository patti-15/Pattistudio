/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Color Light (filter "pattistudio_colorlight"). A soft oval
 * of coloured light, as if a lamp of that colour shone on the scene: behind a
 * character, from one side of an arena, under a title. The falloff is a
 * smooth curve looked up from a table and dithered, so it has no rings.
 *
 * Properties (animatable unless noted):
 *   x, y          the light's centre, fractions of the frame
 *   radius_x, radius_y  its size, fractions of the width and of the height
 *   intensity     0..2
 *   softness      0 = a defined pool of light, 1 = a very gradual glow
 *   flicker       0..1, a gentle irregular flicker like firelight
 *   color         the light's colour (not animated)
 *   blend         "add" (default), "screen" (gentler on bright pictures) or
 *                 "tint" (colours what is there without lightening it)
 */
#include "atmos.h"

#include <cstring>
#include <vector>

using namespace Atmos;

namespace {

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int writable)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    {
        // Switched off: hand the frame on in its own format, with no RGBA round trip.
        mlt_service_lock(MLT_FILTER_SERVICE(filter));
        const mlt_position pos = mlt_filter_get_position(filter, frame);
        const mlt_position len = mlt_filter_get_length2(filter, frame);
        const bool off = anim(p, "intensity", pos, len, 0.6) <= 0.0;
        mlt_service_unlock(MLT_FILTER_SERVICE(filter));
        if (off)
            return mlt_frame_get_image(frame, image, format, width, height, writable);
    }
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 2 || *height < 2 || *format != mlt_image_rgba)
        return error;

    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = mlt_filter_get_length2(filter, frame);
    const double cx = anim(p, "x", pos, len, 0.3);
    const double cy = anim(p, "y", pos, len, 0.5);
    const double rx = std::max(0.005, anim(p, "radius_x", pos, len, 0.35));
    const double ry = std::max(0.005, anim(p, "radius_y", pos, len, 0.6));
    double intensity = std::clamp(anim(p, "intensity", pos, len, 0.6), 0.0, 2.0);
    const double softness = std::clamp(anim(p, "softness", pos, len, 0.6), 0.0, 1.0);
    const double flicker = std::clamp(anim(p, "flicker", pos, len, 0.0), 0.0, 1.0);
    const mlt_color c = color(p, "color", 0xa855f7);
    const char *blendName = mlt_properties_get(p, "blend");
    const int mode = !blendName ? 0 : !strcmp(blendName, "screen") ? 1 : !strcmp(blendName, "tint") ? 2 : 0;
    const double t = seconds(filter, frame);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (flicker > 0.0)
        intensity *= 1.0 - flicker * 0.45 * (fbm(t * 3.1, 0.37, 3) * 1.3 - 0.15);
    if (intensity <= 0.0)
        return 0;

    const int W = *width, H = *height;
    // weight = curve(dx^2 + dy^2): the sum is split by row and column.
    std::vector<float> ax(W), by(H);
    for (int x = 0; x < W; ++x) {
        const double d = ((x + 0.5) / W - cx) / rx;
        ax[x] = float(d * d);
    }
    for (int y = 0; y < H; ++y) {
        const double d = ((y + 0.5) / H - cy) / ry;
        by[y] = float(d * d);
    }
    const int N = 2048;
    std::vector<float> curve(N + 1);
    const double power = 1.0 + 2.5 * softness;
    for (int i = 0; i <= N; ++i) {
        const double r = std::sqrt(double(i) / N);
        const double s = smoothstep(1.0, 0.0, r);
        curve[i] = float(std::pow(s, power) * intensity);
    }
    const float lr = c.r / 255.f, lg = c.g / 255.f, lb = c.b / 255.f;
    const float lum = std::max(1e-3f, 0.2126f * lr + 0.7152f * lg + 0.0722f * lb);
    for (int y = 0; y < H; ++y) {
        if (by[y] >= 1.f)
            continue;
        uint8_t *px = *image + size_t(y) * W * 4;
        for (int x = 0; x < W; ++x, px += 4) {
            const float d2 = ax[x] + by[y];
            if (d2 >= 1.f)
                continue;
            const float w = curve[int(d2 * N)];
            const float d = dither(x, y);
            float r = px[0] / 255.f, g = px[1] / 255.f, b = px[2] / 255.f;
            if (mode == 0) {
                r += lr * w;
                g += lg * w;
                b += lb * w;
            } else if (mode == 1) {
                r = 1 - (1 - r) * (1 - std::min(1.f, lr * w));
                g = 1 - (1 - g) * (1 - std::min(1.f, lg * w));
                b = 1 - (1 - b) * (1 - std::min(1.f, lb * w));
            } else {
                // Tint: keep each pixel's brightness, move its colour to the light's.
                const float y0 = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                const float k = std::min(1.f, w);
                r += (lr / lum * y0 - r) * k;
                g += (lg / lum * y0 - g) * k;
                b += (lb / lum * y0 - b) * k;
            }
            px[0] = uint8_t(std::clamp(r * 255.f + d, 0.f, 255.f) + 0.5f);
            px[1] = uint8_t(std::clamp(g * 255.f + d, 0.f, 255.f) + 0.5f);
            px[2] = uint8_t(std::clamp(b * 255.f + d, 0.f, 255.f) + 0.5f);
        }
    }
    return 0;
}

mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    mlt_frame_push_service(frame, filter);
    mlt_frame_push_get_image(frame, get_image);
    return frame;
}

} // namespace

extern "C" mlt_filter filter_pattistudio_colorlight_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "x", 0.3);
    mlt_properties_set_double(p, "y", 0.5);
    mlt_properties_set_double(p, "radius_x", 0.35);
    mlt_properties_set_double(p, "radius_y", 0.6);
    mlt_properties_set_double(p, "intensity", 0.6);
    mlt_properties_set_double(p, "softness", 0.6);
    mlt_properties_set_double(p, "flicker", 0.0);
    mlt_properties_set(p, "color", "#ffa855f7");
    mlt_properties_set(p, "blend", "add");
    return filter;
}
