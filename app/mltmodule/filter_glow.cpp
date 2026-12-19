/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Glow (filter "pattistudio_glow"). The picture is screened
 * over a soft blurred copy of itself, like frei0r.glow, but the blur is a
 * Gaussian worked out on a picture a quarter of the size or smaller and
 * scaled back up while it is blended. That is many times lighter than
 * frei0r's full size box blur, and the glow fades out smoothly instead of
 * ending in square edges.
 *
 * Properties, all animatable:
 *   0         blur, 0..1, the same scale as frei0r.glow's Blur (so a preset
 *             can switch service and keep its keys): the glow spreads about
 *             blur * (longest side) / 40 pixels.
 *   strength  how much of the glow is laid on, 0..1 (1 = full screen blend).
 */
extern "C" {
#include <framework/mlt.h>
}

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

double anim(mlt_properties p, const char *name, mlt_position pos, mlt_position len, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_anim_get_double(p, name, pos, len) : fallback;
}

// One box blur pass of radius r along each row of an RGBA float picture
// (all four channels at once), edges held at their end values.
void boxRows(const float *in, float *out, int w, int h, int r)
{
    const float scale = 1.0f / float(2 * r + 1);
    for (int y = 0; y < h; ++y) {
        const float *src = in + size_t(y) * w * 4;
        float *dst = out + size_t(y) * w * 4;
        float sum[4];
        for (int ch = 0; ch < 4; ++ch) {
            sum[ch] = src[ch] * float(r);
            for (int i = 0; i < r; ++i)
                sum[ch] += src[std::min(i, w - 1) * 4 + ch];
        }
        for (int i = 0; i < w; ++i) {
            const float *add = src + std::min(i + r, w - 1) * 4;
            const float *sub = src + std::max(i - r, 0) * 4;
            for (int ch = 0; ch < 4; ++ch) {
                sum[ch] += add[ch];
                dst[i * 4 + ch] = sum[ch] * scale;
                sum[ch] -= sub[ch];
            }
        }
    }
}

// The same down the columns, a whole row at a time so it runs along memory.
void boxColumns(const float *in, float *out, int w, int h, int r, std::vector<float> &sum)
{
    const int n = w * 4;
    const float scale = 1.0f / float(2 * r + 1);
    auto row = [&](int y) { return in + size_t(std::clamp(y, 0, h - 1)) * n; };
    sum.assign(n, 0.0f);
    for (int k = -r; k < r; ++k) {
        const float *src = row(k);
        for (int i = 0; i < n; ++i)
            sum[i] += src[i];
    }
    for (int y = 0; y < h; ++y) {
        const float *add = row(y + r), *sub = row(y - r);
        float *dst = out + size_t(y) * n;
        for (int i = 0; i < n; ++i) {
            sum[i] += add[i];
            dst[i] = sum[i] * scale;
            sum[i] -= sub[i];
        }
    }
}

// Radii of three box passes that together blur like a Gaussian of sigma s
// (Kovesi, "Fast almost-Gaussian filtering").
void gaussBoxes(double sigma, int radius[3])
{
    const double wIdeal = std::sqrt(12.0 * sigma * sigma / 3.0 + 1.0);
    int wl = int(std::floor(wIdeal));
    if (wl % 2 == 0)
        --wl;
    wl = std::max(1, wl);
    const int wu = wl + 2;
    const double mIdeal = (12.0 * sigma * sigma - 3.0 * wl * wl - 12.0 * wl - 9.0) / (-4.0 * wl - 4.0);
    const int m = int(std::lround(mIdeal));
    for (int i = 0; i < 3; ++i)
        radius[i] = ((i < m ? wl : wu) - 1) / 2;
}

struct Blend
{
    uint8_t *image;
    int W, H, d, sw, sh;
    const float *small; // sw * sh * 4, the blurred small picture
    int amount;         // 0..256
};

// Screen g over s, then mix by amount/256: s + (255 - s) * g / 255 * amount.
inline uint8_t screenMix(unsigned s, unsigned g, unsigned amount)
{
    unsigned t = (255u - s) * g;
    t = (t + 1u + (t >> 8)) >> 8; // exact / 255
    return uint8_t(s + ((t * amount) >> 8));
}

// Scale the small blurred picture back up (bilinear, sample centres lined
// up) and screen it over the rows of this slice. Each row of the glow is
// built first, so the blend itself is one plain loop over the bytes.
int blendSlice(int, int index, int jobs, void *cookie)
{
    const Blend &b = *static_cast<const Blend *>(cookie);
    const int rows = (b.H + jobs - 1) / jobs;
    const int y0 = index * rows, y1 = std::min(b.H, y0 + rows);
    if (y0 >= y1)
        return 0;
    const int n = b.W * 4;
    // Fixed point: the glow row in 8.8 and the horizontal weights in 0..256.
    std::vector<uint32_t> line(size_t(b.sw) * 4 + 4);
    std::vector<uint8_t> glow(n);
    // Horizontal sample positions are the same for every row.
    std::vector<int> xi(b.W);
    std::vector<uint32_t> xw(b.W);
    for (int x = 0; x < b.W; ++x) {
        const float sx = std::clamp((x + 0.5f) / b.d - 0.5f, 0.0f, float(b.sw - 1));
        const int i = std::min(int(sx), std::max(0, b.sw - 2));
        xi[x] = i * 4;
        xw[x] = b.sw > 1 ? uint32_t(std::lround((sx - i) * 256.0f)) : 0u;
    }
    for (int y = y0; y < y1; ++y) {
        const float sy = std::clamp((y + 0.5f) / b.d - 0.5f, 0.0f, float(b.sh - 1));
        const int r0 = std::min(int(sy), std::max(0, b.sh - 2));
        const int r1 = std::min(r0 + 1, b.sh - 1);
        const float fy = sy - r0;
        const float *a = b.small + size_t(r0) * b.sw * 4, *c = b.small + size_t(r1) * b.sw * 4;
        for (int i = 0; i < b.sw * 4; ++i)
            line[i] = uint32_t(std::clamp(a[i] + (c[i] - a[i]) * fy, 0.0f, 255.0f) * 256.0f + 0.5f);
        // One past the end repeats the last pixel (a picture one small
        // pixel wide reads it as its neighbour).
        for (int ch = 0; ch < 4; ++ch)
            line[size_t(b.sw) * 4 + ch] = line[size_t(b.sw - 1) * 4 + ch];
        for (int x = 0; x < b.W; ++x) {
            const uint32_t *p0 = &line[xi[x]];
            const uint32_t w1 = xw[x], w0 = 256u - w1;
            uint8_t *g = &glow[size_t(x) * 4];
            for (int ch = 0; ch < 4; ++ch)
                g[ch] = uint8_t((p0[ch] * w0 + p0[ch + 4] * w1 + 32768u) >> 16);
        }
        uint8_t *px = b.image + size_t(y) * n;
        const unsigned amount = unsigned(b.amount);
        for (int i = 0; i < n; ++i)
            px[i] = screenMix(px[i], glow[i], amount);
    }
    return 0;
}

void glowImage(uint8_t *image, int W, int H, double blur, double strength)
{
    // frei0r.glow's box reaches r pixels each way; a Gaussian with the same
    // spread (standard deviation) as that box.
    const double r = blur * std::max(W, H) / 40.0;
    const double sigma = std::sqrt(((2.0 * r + 1.0) * (2.0 * r + 1.0) - 1.0) / 12.0);
    const int amount = int(std::lround(strength * 256.0));
    if (r < 0.5) {
        // No blur to speak of: frei0r.glow screens the picture over itself.
        const size_t n = size_t(W) * H * 4;
        uint8_t *px = image;
        for (size_t i = 0; i < n; ++i)
            px[i] = screenMix(px[i], px[i], unsigned(amount));
        return;
    }
    // Work on a picture d times smaller, keeping at least ~1.5 small pixels of
    // spread so the glow stays smooth when it is scaled back up.
    const int d = std::clamp(int(sigma / 1.5), 1, 8);
    const int sw = (W + d - 1) / d, sh = (H + d - 1) / d;

    std::vector<float> a(size_t(sw) * sh * 4), t(a.size());
    // Average each d x d block: add up its rows first (one plain loop along
    // memory), then the d pixels across.
    std::vector<unsigned> rowSum(size_t(W) * 4);
    for (int sy = 0; sy < sh; ++sy) {
        const int yA = sy * d, yB = std::min(H, yA + d);
        std::fill(rowSum.begin(), rowSum.end(), 0u);
        for (int y = yA; y < yB; ++y) {
            const uint8_t *px = image + size_t(y) * W * 4;
            for (int i = 0; i < W * 4; ++i)
                rowSum[i] += px[i];
        }
        for (int sx = 0; sx < sw; ++sx) {
            const int xA = sx * d, xB = std::min(W, xA + d);
            const float scale = 1.0f / float((yB - yA) * (xB - xA));
            float *o = &a[(size_t(sy) * sw + sx) * 4];
            for (int ch = 0; ch < 4; ++ch) {
                unsigned v = 0;
                for (int x = xA; x < xB; ++x)
                    v += rowSum[size_t(x) * 4 + ch];
                o[ch] = float(v) * scale;
            }
        }
    }

    int radius[3];
    gaussBoxes(sigma / d, radius);
    std::vector<float> sum;
    for (int pass = 0; pass < 3; ++pass) {
        if (radius[pass] <= 0)
            continue;
        boxRows(a.data(), t.data(), sw, sh, radius[pass]);
        boxColumns(t.data(), a.data(), sw, sh, radius[pass], sum);
    }

    Blend b{image, W, H, d, sw, sh, a.data(), amount};
    const int jobs = std::clamp(mlt_slices_count_normal(), 1, std::max(1, H / 16));
    mlt_slices_run_normal(jobs, blendSlice, &b);
}

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 1 || *height < 1 || *format != mlt_image_rgba)
        return error;

    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = mlt_filter_get_length2(filter, frame);
    const double blur = std::clamp(anim(p, "0", pos, len, 0.5), 0.0, 1.0);
    const double strength = std::clamp(anim(p, "strength", pos, len, 1.0), 0.0, 1.0);
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));
    if (strength <= 0.0)
        return 0;

    glowImage(*image, *width, *height, blur, strength);
    return 0;
}

mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    mlt_frame_push_service(frame, filter);
    mlt_frame_push_get_image(frame, get_image);
    return frame;
}

} // namespace

extern "C" mlt_filter filter_pattistudio_glow_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "0", 0.5);
    mlt_properties_set_double(p, "strength", 1.0);
    return filter;
}
