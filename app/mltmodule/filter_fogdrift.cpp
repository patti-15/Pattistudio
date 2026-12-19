/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Fog Drift (filter "pattistudio_fogdrift"). Slow, wispy,
 * coloured fog drifting across the picture: fractal noise bent by a second
 * noise (domain warping) so it curls like smoke, kept to a band of the frame
 * with soft edges. Worked out on a grid about 480 points across and smoothly
 * scaled up, then blended per pixel with dithering, so it stays smooth and
 * light (a few milliseconds a frame at 1080p).
 *
 * Properties (animatable unless noted):
 *   amount    how thick the fog is, 0..1
 *   opacity   0..1
 *   color     the fog's colour (not animated)
 *   color2    the colour of the brightest billows (not animated)
 *   scale     size of the puffs, 0.2..4 (1 = about three across the height)
 *   speed     drift speed, 0..5
 *   angle     drift direction in degrees (0 = to the right, 90 = down)
 *   top, bottom  the band the fog fills, fractions of the height
 *   feather   softness of the band's edges, 0..1
 *   contrast  0 = even haze, 1 = distinct wisps
 *   blend     "screen" (glowing fog, default) or "normal" (thick smoke)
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
        const bool off = anim(p, "amount", pos, len, 0.6) <= 0.0 || anim(p, "opacity", pos, len, 1.0) <= 0.0
                         || anim(p, "bottom", pos, len, 1.0) <= anim(p, "top", pos, len, 0.35);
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
    const double amount = std::clamp(anim(p, "amount", pos, len, 0.6), 0.0, 1.0)
                          * std::clamp(anim(p, "opacity", pos, len, 1.0), 0.0, 1.0);
    const double scale = std::clamp(anim(p, "scale", pos, len, 1.0), 0.2, 4.0);
    const double speed = std::clamp(anim(p, "speed", pos, len, 1.0), 0.0, 5.0);
    const double angle = anim(p, "angle", pos, len, 0.0) * Atmos::kPi / 180.0;
    const double top = std::clamp(anim(p, "top", pos, len, 0.35), 0.0, 1.0);
    const double bottom = std::clamp(anim(p, "bottom", pos, len, 1.0), 0.0, 1.0);
    const double feather = std::clamp(anim(p, "feather", pos, len, 0.35), 0.0, 1.0);
    const double contrast = std::clamp(anim(p, "contrast", pos, len, 0.5), 0.0, 1.0);
    const mlt_color c1 = color(p, "color", 0xa855f7);
    const mlt_color c2 = color(p, "color2", 0xe9d5ff);
    const char *blendName = mlt_properties_get(p, "blend");
    const bool normal = blendName && !strcmp(blendName, "normal");
    const double t = seconds(filter, frame);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (amount <= 0.0 || bottom <= top)
        return 0;

    const int W = *width, H = *height;
    const int step = std::max(2, W / 320);
    const int gw = W / step + 2, gh = H / step + 2;
    std::vector<float> cover(size_t(gw) * gh), tone(size_t(gw) * gh);
    const double k = 2.4 / scale;                  // noise units per frame height
    const double drift = t * speed * 0.06 * k;     // ~6% of the height a second at speed 1
    const double dx = std::cos(angle) * drift, dy = std::sin(angle) * drift;
    const double churn = t * speed * 0.05;
    const double lo = 0.36 + 0.08 * contrast, hi = 0.68 - 0.04 * contrast;
    const double gamma = 0.7 + 0.9 * contrast;
    const double f2 = feather * 0.5;
    for (int gy = 0; gy < gh; ++gy) {
        const double yy = double(gy * step) / H;
        double band = 1.0;
        if (top > 0.0)
            band *= smoothstep(top - f2, top + f2, yy);
        if (bottom < 1.0)
            band *= 1.0 - smoothstep(bottom - f2, bottom + f2, yy);
        for (int gx = 0; gx < gw; ++gx) {
            const size_t i = size_t(gy) * gw + gx;
            if (band <= 0.0) {
                cover[i] = 0.f;
                tone[i] = 0.f;
                continue;
            }
            const double px = double(gx * step) / H * k - dx;
            const double py = yy * k - dy;
            const double qx = fbm(px * 0.7 + 3.1, py * 0.7 + churn, 2);
            const double qy = fbm(px * 0.7 - 5.2 + churn * 0.8, py * 0.7 + 1.7, 2);
            const double f = fbm(px + 1.8 * qx, py + 1.8 * qy, 4);
            const double d = std::pow(smoothstep(lo, hi, f), gamma);
            cover[i] = float(d * band * amount);
            tone[i] = float(std::clamp((f - lo) / (hi - lo), 0.0, 1.0));
        }
    }

    // A soft [1 2 1] pass over the grid: fog has no hard edges, and it keeps the
    // bilinear upsampling from showing creases where the noise turns steeply.
    auto soften = [gw, gh](std::vector<float> &v) {
        std::vector<float> t(v.size());
        for (int gy = 0; gy < gh; ++gy)
            for (int gx = 0; gx < gw; ++gx) {
                const size_t i = size_t(gy) * gw + gx;
                const float l = v[gx > 0 ? i - 1 : i], r = v[gx < gw - 1 ? i + 1 : i];
                t[i] = (l + 2.f * v[i] + r) * 0.25f;
            }
        for (int gy = 0; gy < gh; ++gy)
            for (int gx = 0; gx < gw; ++gx) {
                const size_t i = size_t(gy) * gw + gx;
                const float u = t[gy > 0 ? i - gw : i], d = t[gy < gh - 1 ? i + gw : i];
                v[i] = (u + 2.f * t[i] + d) * 0.25f;
            }
    };
    soften(cover);
    soften(tone);

    const float r1 = c1.r / 255.f, g1 = c1.g / 255.f, b1 = c1.b / 255.f;
    const float r2 = c2.r / 255.f, g2 = c2.g / 255.f, b2 = c2.b / 255.f;
    const float inv = 1.f / step;
    for (int y = 0; y < H; ++y) {
        const int gy = y / step;
        const float ty = (y - gy * step) * inv;
        uint8_t *px = *image + size_t(y) * W * 4;
        for (int x = 0; x < W; ++x, px += 4) {
            const int gx = x / step;
            const float tx = (x - gx * step) * inv;
            const size_t i = size_t(gy) * gw + gx;
            auto lerp = [&](const std::vector<float> &v) {
                const float a = v[i] + (v[i + 1] - v[i]) * tx;
                const float b = v[i + gw] + (v[i + gw + 1] - v[i + gw]) * tx;
                return a + (b - a) * ty;
            };
            const float w = lerp(cover);
            if (w <= 0.002f)
                continue;
            const float s = lerp(tone);
            // Darker, deeper hollows and bright billows tinted toward color2.
            const float shade = 0.45f + 0.75f * s;
            const float mix = s * s;
            const float fr = (r1 + (r2 - r1) * mix) * shade;
            const float fg = (g1 + (g2 - g1) * mix) * shade;
            const float fb = (b1 + (b2 - b1) * mix) * shade;
            const float sa = px[3] / 255.f;
            const float sr = px[0] / 255.f * sa, sg = px[1] / 255.f * sa, sb = px[2] / 255.f * sa;
            float orr, og, ob, oa;
            if (normal) {
                orr = sr * (1 - w) + fr * w;
                og = sg * (1 - w) + fg * w;
                ob = sb * (1 - w) + fb * w;
                oa = sa * (1 - w) + w;
            } else {
                const float lr = fr * w, lg = fg * w, lb = fb * w;
                orr = sr + lr - sr * lr;
                og = sg + lg - sg * lg;
                ob = sb + lb - sb * lb;
                oa = sa + w - sa * w;
            }
            const float d = dither(x, y);
            const float div = oa > 1e-4f ? 255.f / oa : 0.f;
            px[0] = uint8_t(std::clamp(orr * div + d, 0.f, 255.f) + 0.5f);
            px[1] = uint8_t(std::clamp(og * div + d, 0.f, 255.f) + 0.5f);
            px[2] = uint8_t(std::clamp(ob * div + d, 0.f, 255.f) + 0.5f);
            px[3] = uint8_t(std::clamp(oa * 255.f, 0.f, 255.f) + 0.5f);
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

extern "C" mlt_filter filter_pattistudio_fogdrift_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "amount", 0.6);
    mlt_properties_set_double(p, "opacity", 1.0);
    mlt_properties_set(p, "color", "#ffa855f7");
    mlt_properties_set(p, "color2", "#ffe9d5ff");
    mlt_properties_set_double(p, "scale", 1.0);
    mlt_properties_set_double(p, "speed", 1.0);
    mlt_properties_set_double(p, "angle", 0.0);
    mlt_properties_set_double(p, "top", 0.35);
    mlt_properties_set_double(p, "bottom", 1.0);
    mlt_properties_set_double(p, "feather", 0.35);
    mlt_properties_set_double(p, "contrast", 0.5);
    mlt_properties_set(p, "blend", "screen");
    return filter;
}
