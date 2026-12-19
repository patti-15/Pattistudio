/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Shadow Fog (filter "pattistudio_fog"). Coloured smoke closes
 * in from the edges of the frame toward the middle, with a soft, drifting,
 * ragged edge: the stealth cut, where the picture is cut under the fog.
 * Works on the YUV picture; the smoke and its edge are worked out on a grid
 * an eighth of the size and smoothly scaled up, so it costs little.
 *
 * Properties, all animatable unless noted:
 *   amount   how far the fog reaches in: 0 none, 1 the whole frame
 *   density  how thick the fog is at its thickest, 0..1
 *   softness the width of its ragged edge, 0..1
 *   color    the smoke's colour (not animated)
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

// Smooth value noise on an integer lattice.
inline double hash(int x, int y)
{
    unsigned h = unsigned(x) * 374761393u + unsigned(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return double((h ^ (h >> 16)) & 0xffff) / 65535.0;
}

inline double noise(double x, double y)
{
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    double fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const double a = hash(ix, iy), b = hash(ix + 1, iy);
    const double c = hash(ix, iy + 1), d = hash(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    *format = mlt_image_yuv422;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 2 || *height < 2 || *format != mlt_image_yuv422)
        return error;

    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = mlt_filter_get_length2(filter, frame);
    const double amount = std::clamp(anim(p, "amount", pos, len, 0.5), 0.0, 1.0);
    const double density = std::clamp(anim(p, "density", pos, len, 0.92), 0.0, 1.0);
    const double softness = std::clamp(anim(p, "softness", pos, len, 0.5), 0.0, 1.0);
    const mlt_color color = mlt_properties_get_color(p, "color");
    mlt_profile profile = mlt_service_profile(MLT_FILTER_SERVICE(filter));
    const double fps = profile ? mlt_profile_fps(profile) : 25.0;
    // The smoke drifts with the clip's own time, so a frame always looks the same.
    const double seconds = double(mlt_frame_get_position(frame)) / std::max(1.0, fps);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (amount <= 0.0 || density <= 0.0)
        return 0;

    const int W = *width, H = *height;
    // The fog's colour in YUV (BT.709, limited range).
    const double fr = color.r, fg = color.g, fb = color.b;
    const double fogY = 16.0 + (0.2126 * fr + 0.7152 * fg + 0.0722 * fb) * 219.0 / 255.0;
    const double fogU = 128.0 + (-0.1146 * fr - 0.3854 * fg + 0.5 * fb) * 224.0 / 255.0;
    const double fogV = 128.0 + (0.5 * fr - 0.4542 * fg - 0.0458 * fb) * 224.0 / 255.0;

    // On a coarse grid: how much fog (0..256) and how bright the smoke is there.
    const int step = 8;
    const int gw = W / step + 2, gh = H / step + 2;
    std::vector<int> cover(size_t(gw) * gh), shade(size_t(gw) * gh);
    // Where the fog edge is, as a distance from the middle (1 = the corners):
    // past the corners at 0 so nothing shows, past the middle at 1.
    const double soft = 0.08 + 0.3 * softness;
    const double edge = 1.0 + 2.0 * soft - amount * (1.0 + 4.0 * soft);
    const double scale = 3.2 / H; // about three smoke puffs across the height
    for (int gy = 0; gy < gh; ++gy) {
        for (int gx = 0; gx < gw; ++gx) {
            const double x = gx * step, y = gy * step;
            const double dx = (x / W - 0.5) * 2.0, dy = (y / H - 0.5) * 2.0;
            // Distance from the middle: 0 there, 1 in the corners.
            const double r = std::sqrt(dx * dx * 0.55 + dy * dy * 0.45);
            const double n1 = noise(x * scale + seconds * 0.35, y * scale - seconds * 0.22);
            const double n2 = noise(x * scale * 2.3 - seconds * 0.5, y * scale * 2.3 + 7.1);
            const double smoke = 0.65 * n1 + 0.35 * n2;
            const double t = (r + (smoke - 0.5) * 2.0 * soft - (edge - soft)) / (2.0 * soft);
            const double m = std::clamp(t, 0.0, 1.0);
            const double w = m * m * (3.0 - 2.0 * m) * density;
            cover[size_t(gy) * gw + gx] = int(std::lround(w * 256.0));
            // Puffs: dark hollows and lighter billows, more contrast than the
            // noise alone gives.
            const double billow = std::clamp((smoke - 0.5) * 1.8 + 0.5, 0.0, 1.0);
            shade[size_t(gy) * gw + gx] = int(std::lround((0.3 + 1.25 * billow * billow) * 256.0));
        }
    }
    const int fY = int(std::lround(fogY)), fU = int(std::lround(fogU)), fV = int(std::lround(fogV));
    std::vector<int> rowCover(W), rowShade(W);
    for (int y = 0; y < H; ++y) {
        const int gy = y / step, ty = ((y % step) * 256) / step;
        bool anyFog = false;
        for (int x = 0; x < W; ++x) {
            const int gx = x / step, tx = ((x % step) * 256) / step;
            const size_t i = size_t(gy) * gw + gx;
            auto lerp = [&](const std::vector<int> &v) {
                const int top = v[i] + (((v[i + 1] - v[i]) * tx) >> 8);
                const int bottom = v[i + gw] + (((v[i + gw + 1] - v[i + gw]) * tx) >> 8);
                return top + (((bottom - top) * ty) >> 8);
            };
            rowCover[x] = lerp(cover);
            rowShade[x] = lerp(shade);
            anyFog = anyFog || rowCover[x] > 0;
        }
        if (!anyFog)
            continue;
        uint8_t *row = *image + size_t(y) * W * 2;
        for (int x = 0; x + 1 < W; x += 2) {
            const int w0 = rowCover[x], w1 = rowCover[x + 1];
            if (!w0 && !w1)
                continue;
            uint8_t *px = row + x * 2;
            // Lighter and darker smoke: the fog's own luma, shaded by the noise.
            const int y0 = std::clamp(16 + (((fY - 16) * rowShade[x]) >> 8), 16, 235);
            const int y1 = std::clamp(16 + (((fY - 16) * rowShade[x + 1]) >> 8), 16, 235);
            px[0] = uint8_t(px[0] + (((y0 - px[0]) * w0) >> 8));
            px[2] = uint8_t(px[2] + (((y1 - px[2]) * w1) >> 8));
            const int wc = (w0 + w1) >> 1;
            px[1] = uint8_t(px[1] + (((fU - px[1]) * wc) >> 8));
            px[3] = uint8_t(px[3] + (((fV - px[3]) * wc) >> 8));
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

extern "C" mlt_filter filter_pattistudio_fog_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "amount", 0.5);
    mlt_properties_set_double(p, "density", 0.92);
    mlt_properties_set_double(p, "softness", 0.5);
    mlt_properties_set(p, "color", "#ff481078");
    return filter;
}
