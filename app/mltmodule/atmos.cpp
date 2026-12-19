/*
 * Copyright (c) 2026 Patti'studio
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "atmos.h"

#include <vector>

namespace Atmos {

void addLight(uint8_t *rgba, int width, int height, const QImage &layer, int ox, int oy, double opacity, bool over)
{
    if (layer.isNull() || opacity <= 0.0)
        return;
    const int k = int(std::lround(std::clamp(opacity, 0.0, 4.0) * 256.0));
    const int x0 = std::max(0, ox), y0 = std::max(0, oy);
    const int x1 = std::min(width, ox + layer.width()), y1 = std::min(height, oy + layer.height());
    for (int y = y0; y < y1; ++y) {
        const auto *src = reinterpret_cast<const uint32_t *>(layer.constScanLine(y - oy));
        uint8_t *dst = rgba + (size_t(y) * width + x0) * 4;
        for (int x = x0; x < x1; ++x, dst += 4) {
            const uint32_t v = src[x - ox];
            if (!(v & 0xff000000u))
                continue;
            const int lr = (int((v >> 16) & 0xff) * k) >> 8;
            const int lg = (int((v >> 8) & 0xff) * k) >> 8;
            const int lb = (int(v & 0xff) * k) >> 8;
            const int la = (int(v >> 24) * k) >> 8;
            const int a = dst[3];
            if (over && a == 255) {
                const int keep = 255 - std::min(255, la);
                dst[0] = uint8_t(std::min(255, (dst[0] * keep + 127) / 255 + lr));
                dst[1] = uint8_t(std::min(255, (dst[1] * keep + 127) / 255 + lg));
                dst[2] = uint8_t(std::min(255, (dst[2] * keep + 127) / 255 + lb));
                continue;
            }
            if (a == 255) {
                dst[0] = uint8_t(std::min(255, dst[0] + lr));
                dst[1] = uint8_t(std::min(255, dst[1] + lg));
                dst[2] = uint8_t(std::min(255, dst[2] + lb));
                continue;
            }
            // Straight alpha: add in premultiplied form, then divide back.
            const int na = std::min(255, a + la);
            if (na <= 0)
                continue;
            const int pr = std::min(255 * 255, dst[0] * a + lr * 255);
            const int pg = std::min(255 * 255, dst[1] * a + lg * 255);
            const int pb = std::min(255 * 255, dst[2] * a + lb * 255);
            dst[0] = uint8_t(std::min(255, pr / na));
            dst[1] = uint8_t(std::min(255, pg / na));
            dst[2] = uint8_t(std::min(255, pb / na));
            dst[3] = uint8_t(na);
        }
    }
}

void addLightScaled(uint8_t *rgba, int width, int height, const QImage &small, int factor, int ox, int oy,
                    double opacity, bool over)
{
    if (small.isNull() || opacity <= 0.0 || factor < 1)
        return;
    const int sw = small.width(), sh = small.height();
    const int k = int(std::lround(std::clamp(opacity, 0.0, 4.0) * 256.0));
    const int x0 = std::max(0, ox), y0 = std::max(0, oy);
    const int x1 = std::min(width, ox + sw * factor), y1 = std::min(height, oy + sh * factor);
    if (x1 <= x0 || y1 <= y0)
        return;
    // Per column: the two source columns and the weight (0..256) of the second.
    std::vector<int> cx(x1 - x0), cw(x1 - x0);
    for (int x = x0; x < x1; ++x) {
        const double f = std::clamp((x - ox + 0.5) / factor - 0.5, 0.0, double(sw - 1));
        const int i = std::min(int(f), std::max(0, sw - 2));
        cx[x - x0] = i;
        cw[x - x0] = sw > 1 ? int((f - i) * 256.0) : 0;
    }
    std::vector<uint32_t> row(sw);
    for (int y = y0; y < y1; ++y) {
        const double f = std::clamp((y - oy + 0.5) / factor - 0.5, 0.0, double(sh - 1));
        const int iy = std::min(int(f), std::max(0, sh - 2));
        const int wy = sh > 1 ? int((f - iy) * 256.0) : 0;
        const auto *r0 = reinterpret_cast<const uint32_t *>(small.constScanLine(iy));
        const auto *r1 = reinterpret_cast<const uint32_t *>(small.constScanLine(std::min(iy + 1, sh - 1)));
        // Blend the two source rows once (channels packed two by two).
        bool any = false;
        for (int i = 0; i < sw; ++i) {
            const uint32_t a = r0[i], c = r1[i];
            const uint32_t rb = ((((a & 0x00ff00ffu) * uint32_t(256 - wy)) + ((c & 0x00ff00ffu) * uint32_t(wy))) >> 8) & 0x00ff00ffu;
            const uint32_t ag = (((((a >> 8) & 0x00ff00ffu) * uint32_t(256 - wy)) + (((c >> 8) & 0x00ff00ffu) * uint32_t(wy))) >> 8) & 0x00ff00ffu;
            row[i] = rb | (ag << 8);
            any = any || row[i];
        }
        if (!any)
            continue;
        uint8_t *dst = rgba + (size_t(y) * width + x0) * 4;
        for (int x = x0; x < x1; ++x, dst += 4) {
            const int i = cx[x - x0], wx = cw[x - x0];
            const uint32_t a = row[i], b = row[std::min(i + 1, sw - 1)];
            if (!((a | b) & 0xff000000u))
                continue;
            const uint32_t rb = ((((a & 0x00ff00ffu) * uint32_t(256 - wx)) + ((b & 0x00ff00ffu) * uint32_t(wx))) >> 8) & 0x00ff00ffu;
            const uint32_t ag = (((((a >> 8) & 0x00ff00ffu) * uint32_t(256 - wx)) + (((b >> 8) & 0x00ff00ffu) * uint32_t(wx))) >> 8) & 0x00ff00ffu;
            const int lb = (int(rb & 0xff) * k) >> 8, lr = (int((rb >> 16) & 0xff) * k) >> 8;
            const int lg = (int(ag & 0xff) * k) >> 8, la = (int((ag >> 16) & 0xff) * k) >> 8;
            const int al = dst[3];
            if (over && al == 255) {
                const int keep = 255 - std::min(255, la);
                dst[0] = uint8_t(std::min(255, (dst[0] * keep + 127) / 255 + lr));
                dst[1] = uint8_t(std::min(255, (dst[1] * keep + 127) / 255 + lg));
                dst[2] = uint8_t(std::min(255, (dst[2] * keep + 127) / 255 + lb));
                continue;
            }
            if (al == 255) {
                dst[0] = uint8_t(std::min(255, dst[0] + lr));
                dst[1] = uint8_t(std::min(255, dst[1] + lg));
                dst[2] = uint8_t(std::min(255, dst[2] + lb));
                continue;
            }
            const int na = std::min(255, al + la);
            if (na <= 0)
                continue;
            dst[0] = uint8_t(std::min(255, std::min(255 * 255, dst[0] * al + lr * 255) / na));
            dst[1] = uint8_t(std::min(255, std::min(255 * 255, dst[1] * al + lg * 255) / na));
            dst[2] = uint8_t(std::min(255, std::min(255 * 255, dst[2] * al + lb * 255) / na));
            dst[3] = uint8_t(na);
        }
    }
}

} // namespace Atmos
