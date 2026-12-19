/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Side Fade (filter "pattistudio_sidefade"). One side of the
 * picture fades smoothly into a dark colour, leaving room for a character or
 * a title while the game still plays on the other side. Can fade both sides
 * (edges) and take the colour out of the faded part. Dithered, no banding.
 *
 * Properties (animatable unless noted):
 *   angle      direction in degrees: 0 = dark on the left, 180 = on the
 *              right, 90 = at the top, 270 = at the bottom
 *   start, end where the fade begins (fully dark before it) and ends
 *              (untouched after it), fractions across the frame
 *   darkness   how dark the faded side gets, 0..1
 *   desaturate how much colour leaves the faded side, 0..1
 *   both       1 = fade both opposite sides (not animated)
 *   color      the colour it fades to (not animated)
 */
#include "atmos.h"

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
        const bool off = anim(p, "darkness", pos, len, 0.9) <= 0.0 && anim(p, "desaturate", pos, len, 0.3) <= 0.0;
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
    const double angle = anim(p, "angle", pos, len, 0.0) * Atmos::kPi / 180.0;
    double start = anim(p, "start", pos, len, 0.1);
    double end = anim(p, "end", pos, len, 0.6);
    const double darkness = std::clamp(anim(p, "darkness", pos, len, 0.9), 0.0, 1.0);
    const double desat = std::clamp(anim(p, "desaturate", pos, len, 0.3), 0.0, 1.0);
    const bool both = num(p, "both", 0.0) != 0.0;
    const mlt_color c = color(p, "color", 0x050608);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (darkness <= 0.0 && desat <= 0.0)
        return 0;
    if (end < start)
        std::swap(start, end);

    const int W = *width, H = *height;
    // u runs 0..1 from the dark side across the frame.
    const double ca = std::cos(angle), sa = std::sin(angle);
    const double span = std::abs(ca) + std::abs(sa);
    std::vector<float> ux(W), uy(H);
    for (int x = 0; x < W; ++x)
        ux[x] = float(((x + 0.5) / W - 0.5) * ca / span);
    for (int y = 0; y < H; ++y)
        uy[y] = float(((y + 0.5) / H - 0.5) * sa / span);
    const int N = 1024;
    std::vector<float> curve(N + 1);
    for (int i = 0; i <= N; ++i) {
        const double u = double(i) / N;
        curve[i] = float(1.0 - smoothstep(start, end, u));
    }
    const float fr = c.r / 255.f, fg = c.g / 255.f, fb = c.b / 255.f;
    for (int y = 0; y < H; ++y) {
        uint8_t *px = *image + size_t(y) * W * 4;
        for (int x = 0; x < W; ++x, px += 4) {
            float u = ux[x] + uy[y] + 0.5f;
            if (both)
                u = std::min(u, 1.f - u) * 2.f;
            const float w = curve[std::clamp(int(u * N), 0, N)];
            if (w <= 0.f)
                continue;
            float r = px[0] / 255.f, g = px[1] / 255.f, b = px[2] / 255.f;
            const float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            const float s = float(desat) * w;
            r += (l - r) * s;
            g += (l - g) * s;
            b += (l - b) * s;
            const float k = float(darkness) * w;
            r += (fr - r) * k;
            g += (fg - g) * k;
            b += (fb - b) * k;
            const float d = dither(x, y);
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

extern "C" mlt_filter filter_pattistudio_sidefade_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "angle", 0.0);
    mlt_properties_set_double(p, "start", 0.1);
    mlt_properties_set_double(p, "end", 0.6);
    mlt_properties_set_double(p, "darkness", 0.9);
    mlt_properties_set_double(p, "desaturate", 0.3);
    mlt_properties_set_double(p, "both", 0.0);
    mlt_properties_set(p, "color", "#ff050608");
    return filter;
}
