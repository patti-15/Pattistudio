/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Patti'studio: Blade Slash (filter "pattistudio_slash"). One or two blade
 * strokes cut across the frame: each is drawn from one end to the other as a
 * thin white core in a coloured glow, thickest in the middle like a blade
 * trail. With `split`, the picture is cut along the drawn strokes and the
 * pieces slide apart along them, as if sliced (the Dagger Slash cut).
 *
 * Properties, all animatable unless noted:
 *   draw1, draw2   how far each stroke is drawn, 0 (none) .. 1 (across)
 *   angle1, angle2 the stroke's direction, degrees from horizontal
 *   offset1, offset2  the stroke's distance from the centre, fraction of
 *                  the height (perpendicular to the stroke)
 *   glow           the strokes' brightness, 0..1 (fade them out with it)
 *   thickness      the core's half width at its thickest, fraction of height
 *   split          how far the pieces on each side of a stroke slide apart,
 *                  fraction of the width
 *   color1, color2 the glow colours (not animated)
 */
extern "C" {
#include <framework/mlt.h>
}

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;

double anim(mlt_properties p, const char *name, mlt_position pos, mlt_position len, double fallback)
{
    const char *v = mlt_properties_get(p, name);
    return (v && *v) ? mlt_properties_anim_get_double(p, name, pos, len) : fallback;
}

struct Stroke
{
    bool on{false};
    double tx{1}, ty{0};   // along the stroke
    double nx{0}, ny{1};   // across it
    double ox{0}, oy{0};   // a point on it, pixels
    double head{0};        // drawn up to this share of its length
    double r{0}, g{0}, b{0}; // glow colour, 0..1
    bool cuts{false};      // the picture is split along it
};

struct Job
{
    uint8_t *image;
    const uint8_t *source; // a copy when the picture is split, else null
    int W, H;
    Stroke s[2];
    double length;    // of each stroke, pixels (the frame's diagonal)
    double half;      // core half width at its thickest, pixels
    double glow;      // 0..1
    double split;     // pixels
};

inline double smooth(double t)
{
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// The light across a stroke by distance in core half widths, worked out once.
constexpr double kReach = 24.0; // past this the light is too faint to see
constexpr int kSteps = 16;      // table entries per core half width
struct Profile
{
    float core[int(kReach) * kSteps + 1];
    float halo[int(kReach) * kSteps + 1];
    float dim[int(kReach) * kSteps + 1];
    float blade[257]; // the stroke's thickness along it, 0..1 of its length
    Profile()
    {
        for (int i = 0; i <= int(kReach) * kSteps; ++i) {
            const double r = double(i) / kSteps;
            core[i] = float(std::pow(std::max(0.0, 1.0 - r), 0.6));
            // A tight bright glow in the stroke's colour, a wide soft one,
            // and a shade around it so the light reads on bright ground.
            halo[i] = float(std::exp(-r / 2.2) * 0.9 + std::exp(-r / 7.0) * 0.35);
            dim[i] = float(std::exp(-r / 5.0) * 0.3);
        }
        // A blade trail: thin at both ends, thickest in the middle.
        for (int i = 0; i <= 256; ++i)
            blade[i] = float(0.2 + 0.8 * std::sin(kPi * i / 256.0));
    }
};
const Profile &profile()
{
    static const Profile table;
    return table;
}

int slice(int, int index, int jobs, void *cookie)
{
    const Job &j = *static_cast<const Job *>(cookie);
    const Profile &t = profile();
    const int rows = (j.H + jobs - 1) / jobs;
    const int y0 = index * rows, y1 = std::min(j.H, y0 + rows);
    const double cx = j.W * 0.5, cy = j.H * 0.5;
    const bool cuts = j.source && (j.s[0].cuts || j.s[1].cuts);
    const double reach = std::max(0.6, j.half) * kReach;
    std::vector<float> add(size_t(j.W) * 3), dim(j.W);
    for (int y = y0; y < y1; ++y) {
        uint8_t *row = j.image + size_t(y) * j.W * 4;
        const double py = y + 0.5 - cy;
        if (cuts) {
            // Each side of a stroke slides half the split along it.
            for (int x = 0; x < j.W; ++x) {
                const double px = x + 0.5 - cx;
                double sx = x, sy = y;
                for (const Stroke &s : j.s) {
                    if (!s.cuts)
                        continue;
                    const double across = (px - s.ox) * s.nx + (py - s.oy) * s.ny;
                    const double way = across < 0 ? -0.5 : 0.5;
                    sx -= way * j.split * s.tx;
                    sy -= way * j.split * s.ty;
                }
                const int ix = std::clamp(int(std::lround(sx)), 0, j.W - 1);
                const int iy = std::clamp(int(std::lround(sy)), 0, j.H - 1);
                if (ix == x && iy == y)
                    continue;
                const uint8_t *src = j.source + (size_t(iy) * j.W + ix) * 4;
                uint8_t *out = row + size_t(x) * 4;
                out[0] = src[0];
                out[1] = src[1];
                out[2] = src[2];
            }
        }
        if (j.glow <= 0.0)
            continue;
        int lo = j.W, hi = -1;
        for (const Stroke &s : j.s) {
            if (!s.on || s.head <= 0.0)
                continue;
            // The pixels of this row within reach of the stroke.
            const double c = (0.5 - cx - s.ox) * s.nx + (py - s.oy) * s.ny;
            int a = 0, b = j.W - 1;
            if (std::abs(s.nx) > 1e-9) {
                double x0 = (-reach - c) / s.nx, x1 = (reach - c) / s.nx;
                if (x0 > x1)
                    std::swap(x0, x1);
                a = std::max(0, int(std::floor(x0)));
                b = std::min(j.W - 1, int(std::ceil(x1)));
            } else if (std::abs(c) > reach) {
                continue;
            }
            if (a > b)
                continue;
            lo = std::min(lo, a);
            hi = std::max(hi, b);
        }
        if (lo > hi)
            continue;
        std::fill(add.begin() + size_t(lo) * 3, add.begin() + size_t(hi + 1) * 3, 0.0f);
        std::fill(dim.begin() + lo, dim.begin() + hi + 1, 0.0f);
        for (const Stroke &s : j.s) {
            if (!s.on || s.head <= 0.0)
                continue;
            const double qy = py - s.oy;
            for (int x = lo; x <= hi; ++x) {
                const double qx = x + 0.5 - cx - s.ox;
                const double d = std::abs(qx * s.nx + qy * s.ny);
                if (d > reach)
                    continue;
                const double u = (qx * s.tx + qy * s.ty) / j.length + 0.5; // 0..1 along
                if (u < 0.0 || u > s.head || u > 1.0)
                    continue;
                // The newest part, near the head, comes in over a short run.
                const double w = std::max(0.6, j.half * t.blade[int(u * 256.0)]);
                const double r = d / w;
                if (r >= kReach)
                    continue;
                const double in = smooth((s.head - u) / 0.05) * j.glow;
                const int i = int(r * kSteps);
                const float core = float(t.core[i] * in), halo = float(t.halo[i] * in);
                float *a = &add[size_t(x) * 3];
                a[0] += core + halo * float(s.r);
                a[1] += core * 0.92f + halo * float(s.g);
                a[2] += core + halo * float(s.b);
                dim[x] += float(t.dim[i] * in);
            }
        }
        for (int x = lo; x <= hi; ++x) {
            const float *a = &add[size_t(x) * 3];
            if (a[0] <= 0.0f && a[1] <= 0.0f && a[2] <= 0.0f)
                continue;
            // Shade, then screen the light over the picture.
            uint8_t *out = row + size_t(x) * 4;
            const float keep = 1.0f - std::min(0.6f, dim[x]);
            for (int ch = 0; ch < 3; ++ch) {
                const float base = out[ch] * keep;
                out[ch] = uint8_t(base + (255.0f - base) * std::min(1.0f, a[ch]) + 0.5f);
            }
        }
    }
    return 0;
}

int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    auto filter = static_cast<mlt_filter>(mlt_frame_pop_service(frame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *width < 2 || *height < 2 || *format != mlt_image_rgba)
        return error;

    Job j;
    j.image = *image;
    j.source = nullptr;
    j.W = *width;
    j.H = *height;
    mlt_service_lock(MLT_FILTER_SERVICE(filter));
    const mlt_position pos = mlt_filter_get_position(filter, frame);
    const mlt_position len = mlt_filter_get_length2(filter, frame);
    const double draw[2] = {std::clamp(anim(p, "draw1", pos, len, 1.0), 0.0, 1.0),
                            std::clamp(anim(p, "draw2", pos, len, 0.0), 0.0, 1.0)};
    const double angle[2] = {anim(p, "angle1", pos, len, 35.0), anim(p, "angle2", pos, len, -35.0)};
    const double offset[2] = {anim(p, "offset1", pos, len, 0.0), anim(p, "offset2", pos, len, 0.0)};
    j.glow = std::clamp(anim(p, "glow", pos, len, 1.0), 0.0, 1.0);
    j.half = std::max(0.0, anim(p, "thickness", pos, len, 0.007)) * j.H;
    j.split = anim(p, "split", pos, len, 0.0) * j.W;
    const mlt_color colors[2] = {mlt_properties_get_color(p, "color1"),
                                 mlt_properties_get_color(p, "color2")};
    mlt_service_unlock(MLT_FILTER_SERVICE(filter));

    j.length = std::hypot(double(j.W), double(j.H));
    bool any = false;
    for (int i = 0; i < 2; ++i) {
        Stroke &s = j.s[i];
        // Drawn from just off one end to just past the other.
        s.head = draw[i] * 1.1 - 0.05;
        s.on = draw[i] > 0.0;
        const double a = angle[i] * kPi / 180.0;
        s.tx = std::cos(a);
        s.ty = std::sin(a);
        s.nx = -s.ty;
        s.ny = s.tx;
        s.ox = s.nx * offset[i] * j.H;
        s.oy = s.ny * offset[i] * j.H;
        s.r = colors[i].r / 255.0;
        s.g = colors[i].g / 255.0;
        s.b = colors[i].b / 255.0;
        // Only a stroke drawn all the way across cuts the picture in two.
        s.cuts = s.on && draw[i] >= 0.999 && std::abs(j.split) > 0.25;
        any = any || (s.on && (j.glow > 0.0 || s.cuts));
    }
    if (!any)
        return 0;
    std::vector<uint8_t> copy;
    if (j.s[0].cuts || j.s[1].cuts) {
        copy.assign(*image, *image + size_t(j.W) * j.H * 4);
        j.source = copy.data();
    }
    const int jobs = std::clamp(mlt_slices_count_normal(), 1, std::max(1, j.H / 16));
    mlt_slices_run_normal(jobs, slice, &j);
    return 0;
}

mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    mlt_frame_push_service(frame, filter);
    mlt_frame_push_get_image(frame, get_image);
    return frame;
}

} // namespace

extern "C" mlt_filter filter_pattistudio_slash_init(mlt_profile, mlt_service_type, const char *, char *)
{
    mlt_filter filter = mlt_filter_new();
    if (!filter)
        return nullptr;
    filter->process = process;
    mlt_properties p = MLT_FILTER_PROPERTIES(filter);
    mlt_properties_set_double(p, "draw1", 1.0);
    mlt_properties_set_double(p, "draw2", 0.0);
    mlt_properties_set_double(p, "angle1", 35.0);
    mlt_properties_set_double(p, "angle2", -35.0);
    mlt_properties_set_double(p, "offset1", 0.0);
    mlt_properties_set_double(p, "offset2", 0.0);
    mlt_properties_set_double(p, "glow", 1.0);
    mlt_properties_set_double(p, "thickness", 0.007);
    mlt_properties_set_double(p, "split", 0.0);
    mlt_properties_set(p, "color1", "#ffa855f7");
    mlt_properties_set(p, "color2", "#ffd81838");
    return filter;
}
