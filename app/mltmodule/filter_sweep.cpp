/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Light Sweep (filter "pattistudio_sweep"). A slanted band of
 * light with soft edges: inside it the picture is brightened and washed out,
 * like avfilter.eq through a Mask: Simple Shape, in one pass over the YUV
 * picture (no RGBA conversion, no mask layer to composite).
 *
 * Properties, all animatable: x (band centre, fraction of the width),
 * width (half width, fraction of the width), light (added brightness, 0..1),
 * saturation (inside the band, 1 = unchanged), angle (degrees from upright),
 * softness (soft part of each edge, fraction of the half width), tint (how far
 * the colour inside the band moves toward tint_color, 0..1; Light Leak).
 * tint_color is not animated.
 */
extern "C" {
#include <framework/mlt.h>
}

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

double anim(mlt_properties p, const char *name, mlt_position pos, mlt_position len, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_anim_get_double(p, name, pos, len) : fallback;
}

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    *format = mlt_image_yuv422;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 2 || *height < 1 || *format != mlt_image_yuv422)
        return error;

    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = mlt_filter_get_length2(filter, frame);
    const double cx = anim(p, "x", pos, len, 0.5);
    const double half = std::max(1e-4, anim(p, "width", pos, len, 0.1));
    const double light = std::clamp(anim(p, "light", pos, len, 0.5), -1.0, 1.0);
    const double saturation = std::clamp(anim(p, "saturation", pos, len, 0.4), 0.0, 3.0);
    const double angle = anim(p, "angle", pos, len, 20.0);
    const double softness = std::clamp(anim(p, "softness", pos, len, 0.35), 0.0, 1.0);
    const double tint = std::clamp(anim(p, "tint", pos, len, 0.0), 0.0, 1.0);
    const mlt_color tc = mlt_properties_get_color(p, "tint_color");
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (light == 0.0 && saturation == 1.0 && tint == 0.0)
        return 0;
    // The tint colour's chroma (BT.709, limited range), as offsets from 128.
    const int tintU = int(std::lround((-0.1146 * tc.r - 0.3854 * tc.g + 0.5 * tc.b) * 224.0 / 255.0));
    const int tintV = int(std::lround((0.5 * tc.r - 0.4542 * tc.g - 0.0458 * tc.b) * 224.0 / 255.0));
    const int tintAmount = int(std::lround(tint * 256.0));

    const int W = *width, H = *height;
    // The band leans by `angle`: its centre moves sideways down the frame.
    const double lean = std::tan(angle * 3.14159265358979323846 / 180.0) * double(H) / double(W);
    const double inner = half * (1.0 - softness);
    const double soft = std::max(1e-6, half - inner);
    const int add = int(std::lround(light * 255.0));
    const int gain = int(std::lround(saturation * 256.0));
    // Weight per x for one row, 0..256; rows only shift the band sideways.
    std::vector<int> weight(W);
    for (int y = 0; y < H; ++y) {
        const double centre = cx + (double(y) / H - 0.5) * lean;
        int first = std::max(0, int(std::floor((centre - half) * W)));
        int last = std::min(W - 1, int(std::ceil((centre + half) * W)));
        if (first > last)
            continue;
        for (int x = first; x <= last; ++x) {
            const double d = std::abs((x + 0.5) / W - centre);
            double w = 1.0;
            if (d >= half)
                w = 0.0;
            else if (d > inner) {
                const double t = (d - inner) / soft;
                w = 1.0 - t * t * (3.0 - 2.0 * t);
            }
            weight[x] = int(std::lround(w * 256.0));
        }
        first &= ~1; // whole Y U Y V pairs
        uint8_t *row = *image + size_t(y) * W * 2;
        for (int x = first; x <= last && x + 1 < W + 1; x += 2) {
            uint8_t *px = row + x * 2;
            const int w0 = weight[x], w1 = x + 1 < W ? weight[x + 1] : w0;
            if (!w0 && !w1)
                continue;
            const int y0 = std::clamp(px[0] + ((add * w0) >> 8), 0, 255);
            const int y1 = x + 1 < W ? std::clamp(px[2] + ((add * w1) >> 8), 0, 255) : y0;
            px[0] = uint8_t(y0);
            if (x + 1 < W)
                px[2] = uint8_t(y1);
            const int wc = (w0 + w1) >> 1;
            // Near white there is no room left for colour (in RGB the
            // channels clip): fade the chroma out over the last 64 levels.
            const int room = std::clamp((255 - ((y0 + y1) >> 1)) * 4, 0, 256);
            for (int c : {1, 3}) {
                const int v = px[c] - 128;
                int washed = (((v * gain) >> 8) * room) >> 8;
                if (tintAmount) {
                    const int target = ((c == 1 ? tintU : tintV) * room) >> 8;
                    washed += ((target - washed) * tintAmount) >> 8;
                }
                px[c] = uint8_t(std::clamp(128 + v + (((washed - v) * wc) >> 8), 0, 255));
            }
        }
        // Clear the weights this row set (the next row starts elsewhere).
        std::fill(weight.begin() + std::max(0, first), weight.begin() + last + 1, 0);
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

extern "C" mlt_filter filter_pattistudio_sweep_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "x", 0.5);
    mlt_properties_set_double(p, "width", 0.1);
    mlt_properties_set_double(p, "light", 0.5);
    mlt_properties_set_double(p, "saturation", 0.4);
    mlt_properties_set_double(p, "angle", 20);
    mlt_properties_set_double(p, "softness", 0.35);
    mlt_properties_set_double(p, "tint", 0.0);
    mlt_properties_set(p, "tint_color", "#ffffa040");
    return filter;
}
