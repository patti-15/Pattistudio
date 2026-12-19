/*
 * Copyright (c) 2026 Patti'studio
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

#include "animatedoutline.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace AnimatedOutline {

static const int kFps = 25;
static const int kTraceSize = 480; // outlines are traced on a copy this big at most

QList<QPair<QString, QString>> presets()
{
    return {{QStringLiteral("electric:#4db0ff"),
             QCoreApplication::translate("AnimatedOutline", "Electric Outline")},
            {QStringLiteral("electric:#b46bff"),
             QCoreApplication::translate("AnimatedOutline", "Electric Outline (purple)")},
            {QStringLiteral("electric:#ffc83d"),
             QCoreApplication::translate("AnimatedOutline", "Electric Outline (gold)")},
            {QStringLiteral("neon:#40ff1f"),
             QCoreApplication::translate("AnimatedOutline", "Neon Outline")},
            {QStringLiteral("neon:#ff3df0"),
             QCoreApplication::translate("AnimatedOutline", "Neon Outline (pink)")},
            {QStringLiteral("neon:#3dd8ff"),
             QCoreApplication::translate("AnimatedOutline", "Neon Outline (cyan)")},
            {QStringLiteral("fire:#ff7a1a"),
             QCoreApplication::translate("AnimatedOutline", "Fire Outline")},
            {QStringLiteral("fire:#3d9bff"),
             QCoreApplication::translate("AnimatedOutline", "Fire Outline (blue)")},
            {QStringLiteral("rgb:#ff2d55"),
             QCoreApplication::translate("AnimatedOutline", "RGB Gaming Outline")},
            {QStringLiteral("pulse:#ff3d5a"),
             QCoreApplication::translate("AnimatedOutline", "Pulse Outline")},
            {QStringLiteral("pulse:#ffd23d"),
             QCoreApplication::translate("AnimatedOutline", "Pulse Outline (gold)")}};
}

Style styleFor(const QString &key)
{
    Style style;
    style.id = key.section(':', 0, 0);
    static const QStringList known{"neon", "fire", "rgb", "pulse"};
    if (!known.contains(style.id))
        style.id = QStringLiteral("electric");
    style.color = QColor(key.section(':', 1, 1));
    if (!style.color.isValid()) {
        static const QHash<QString, QString> defaults{{"neon", "#40ff1f"}, {"fire", "#ff7a1a"},
                                                      {"rgb", "#ff2d55"}, {"pulse", "#ff3d5a"}};
        style.color = QColor(defaults.value(style.id, QStringLiteral("#4db0ff")));
    }
    for (const auto &preset : presets())
        if (preset.first == key)
            style.name = preset.second;
    return style;
}

QRectF fittedRect(const QSize &imageSize, const QSize &frameSize)
{
    if (imageSize.isEmpty() || frameSize.isEmpty())
        return QRectF(QPointF(0, 0), QSizeF(frameSize));
    const double s = std::min(double(frameSize.width()) / imageSize.width(),
                              double(frameSize.height()) / imageSize.height());
    const QSizeF size(imageSize.width() * s, imageSize.height() * s);
    return QRectF(QPointF((frameSize.width() - size.width()) / 2,
                          (frameSize.height() - size.height()) / 2),
                  size);
}

// Moore-neighbour boundary tracing on a mask with a one pixel empty border.
static QPolygonF trace(const QVector<uchar> &mask, int w, QVector<uchar> &seen, int sx, int sy)
{
    // Clockwise on screen (y down), starting west.
    static const int dx[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    static const int dy[8] = {0, -1, -1, -1, 0, 1, 1, 1};
    auto dirOf = [](int ddx, int ddy) {
        for (int d = 0; d < 8; ++d)
            if (dx[d] == ddx && dy[d] == ddy)
                return d;
        return 0;
    };
    QPolygonF points;
    int cx = sx, cy = sy;
    int back = 0; // the west neighbour is empty: that is where we came from
    const int limit = int(mask.size()) * 2;
    for (int steps = 0; steps < limit; ++steps) {
        points << QPointF(cx + 0.5, cy + 0.5);
        seen[cy * w + cx] = 1;
        int found = -1;
        for (int k = 1; k <= 8; ++k) {
            const int d = (back + k) % 8;
            if (mask[(cy + dy[d]) * w + cx + dx[d]]) {
                found = d;
                break;
            }
        }
        if (found < 0)
            break; // a lonely pixel
        const int prev = (found + 7) % 8;
        const int nx = cx + dx[found], ny = cy + dy[found];
        back = dirOf(cx + dx[prev] - nx, cy + dy[prev] - ny);
        cx = nx;
        cy = ny;
        if (cx == sx && cy == sy)
            break;
    }
    return points;
}

static double length(const QPolygonF &polygon)
{
    double total = 0;
    for (int i = 0; i < polygon.size(); ++i)
        total += QLineF(polygon[i], polygon[(i + 1) % polygon.size()]).length();
    return total;
}

// Even spacing along the closed outline, then a light smoothing so the
// pixel staircase does not show.
static QPolygonF resample(const QPolygonF &polygon, double step)
{
    const double total = length(polygon);
    const int n = std::max(8, int(total / step));
    QPolygonF even;
    even.reserve(n);
    int i = 0;
    double at = 0; // arc length at polygon[i]
    for (int k = 0; k < n; ++k) {
        const double target = total * k / n;
        while (true) {
            const double seg = QLineF(polygon[i], polygon[(i + 1) % polygon.size()]).length();
            if (at + seg >= target || i == polygon.size() - 1) {
                const double t = seg > 0 ? std::clamp((target - at) / seg, 0.0, 1.0) : 0.0;
                const QPointF a = polygon[i], b = polygon[(i + 1) % polygon.size()];
                even << a + (b - a) * t;
                break;
            }
            at += seg;
            ++i;
        }
    }
    QPolygonF smooth(even.size());
    for (int k = 0; k < even.size(); ++k) {
        QPointF sum;
        for (int j = -2; j <= 2; ++j)
            sum += even[(k + j + even.size()) % even.size()];
        smooth[k] = sum / 5.0;
    }
    return smooth;
}

// Patti'studio (owner report 2026-12-17: a logo exported on a dark
// background got a square Fire Outline): a picture with no transparent
// pixels whose edge is one plain colour gets that colour keyed out, flooding
// in from the edge, so the outline follows the drawing and dark parts inside
// it stay. Returns a null image when the edge is not one colour.
static QImage keyedBackground(const QImage &source)
{
    QImage image = source.scaled(source.size().boundedTo(QSize(kTraceSize, kTraceSize)),
                                 Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation)
                       .convertToFormat(QImage::Format_ARGB32);
    const int w = image.width(), h = image.height();
    if (w < 8 || h < 8)
        return QImage();
    for (int y = 0; y < h; ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < w; ++x)
            if (qAlpha(line[x]) < 250)
                return QImage(); // it has transparency of its own
    }
    // The edge colour: the median of the border pixels, channel by channel.
    QVector<int> r, g, b;
    auto take = [&](int x, int y) {
        const QRgb c = image.pixel(x, y);
        r << qRed(c);
        g << qGreen(c);
        b << qBlue(c);
    };
    for (int x = 0; x < w; ++x) {
        take(x, 0);
        take(x, h - 1);
    }
    for (int y = 1; y < h - 1; ++y) {
        take(0, y);
        take(w - 1, y);
    }
    auto median = [](QVector<int> v) {
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        return v[v.size() / 2];
    };
    const int br = median(r), bg = median(g), bb = median(b);
    const int tolerance = 42;
    auto near = [&](QRgb c) {
        return std::abs(qRed(c) - br) + std::abs(qGreen(c) - bg) + std::abs(qBlue(c) - bb)
               <= tolerance;
    };
    int edgeNear = 0;
    for (int i = 0; i < r.size(); ++i)
        edgeNear += std::abs(r[i] - br) + std::abs(g[i] - bg) + std::abs(b[i] - bb) <= tolerance;
    if (edgeNear < r.size() * 9 / 10)
        return QImage(); // a photo or a busy edge: keep the rectangle
    // Flood the background in from the edge.
    QVector<uchar> background(w * h, 0);
    QVector<int> stack;
    auto push = [&](int x, int y) {
        const int i = y * w + x;
        if (!background[i] && near(image.pixel(x, y))) {
            background[i] = 1;
            stack << i;
        }
    };
    for (int x = 0; x < w; ++x) {
        push(x, 0);
        push(x, h - 1);
    }
    for (int y = 0; y < h; ++y) {
        push(0, y);
        push(w - 1, y);
    }
    while (!stack.isEmpty()) {
        const int i = stack.takeLast();
        const int x = i % w, y = i / w;
        if (x > 0)
            push(x - 1, y);
        if (x < w - 1)
            push(x + 1, y);
        if (y > 0)
            push(x, y - 1);
        if (y < h - 1)
            push(x, y + 1);
    }
    int kept = 0;
    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < w; ++x) {
            if (background[y * w + x])
                line[x] = qRgba(0, 0, 0, 0);
            else
                ++kept;
        }
    }
    if (kept < w * h / 200 || kept > w * h * 95 / 100)
        return QImage();
    // Back to the source's size so the caller scales the outline the same way.
    return image.scaled(source.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

QList<QPolygonF> outlines(const QImage &input, int maxContours)
{
    QList<QPolygonF> result;
    if (input.isNull())
        return result;
    const QImage keyed = keyedBackground(input);
    const QImage &source = keyed.isNull() ? input : keyed;
    const QImage image = source.hasAlphaChannel()
                             ? source.scaled(source.size().boundedTo(QSize(kTraceSize, kTraceSize)),
                                             Qt::KeepAspectRatio,
                                             Qt::SmoothTransformation)
                                   .convertToFormat(QImage::Format_ARGB32)
                             : QImage();
    if (image.isNull()) {
        // No transparency: the frame goes round the whole picture.
        const QRectF r(QPointF(0, 0), QSizeF(source.size()));
        result << resample(QPolygonF(r).mid(0, 4), std::max(r.width(), r.height()) / 200.0);
        return result;
    }
    const double scale = double(source.width()) / image.width();
    const int w = image.width() + 2, h = image.height() + 2;
    QVector<uchar> mask(w * h, 0), seen(w * h, 0);
    int opaque = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) >= 128) {
                mask[(y + 1) * w + x + 1] = 1;
                ++opaque;
            }
        }
    }
    if (opaque == 0)
        return result;
    if (opaque == image.width() * image.height()) {
        const QRectF r(QPointF(0, 0), QSizeF(source.size()));
        result << resample(QPolygonF(r).mid(0, 4), std::max(r.width(), r.height()) / 200.0);
        return result;
    }
    QList<QPolygonF> found;
    for (int y = 1; y < h - 1; ++y) {
        for (int x = 1; x < w - 1; ++x) {
            const int i = y * w + x;
            if (mask[i] && !mask[i - 1] && !seen[i]) {
                QPolygonF polygon = trace(mask, w, seen, x, y);
                if (polygon.size() >= 24)
                    found << polygon;
            }
        }
    }
    std::sort(found.begin(), found.end(), [](const QPolygonF &a, const QPolygonF &b) {
        return a.size() > b.size();
    });
    const int longest = found.isEmpty() ? 0 : int(found.first().size());
    for (const auto &polygon : std::as_const(found)) {
        // Tiny specks (anti-aliasing crumbs, dust) would only flicker.
        if (result.size() >= maxContours || polygon.size() < longest / 12)
            break;
        QPolygonF mapped;
        mapped.reserve(polygon.size());
        for (const auto &p : polygon)
            mapped << QPointF((p.x() - 1) * scale, (p.y() - 1) * scale);
        result << resample(mapped, 2.0 * scale);
    }
    return result;
}

// ---------------------------------------------------------------- Lottie

static QJsonArray color(const QColor &c)
{
    return {std::round(c.redF() * 1000) / 1000, std::round(c.greenF() * 1000) / 1000,
            std::round(c.blueF() * 1000) / 1000, 1};
}

static QJsonObject fixed(const QJsonValue &v)
{
    return {{"a", 0}, {"k", v}};
}

static QJsonObject path(const QPolygonF &points, bool closed)
{
    QJsonArray v, zero;
    for (const auto &p : points) {
        v.append(QJsonArray{std::round(p.x() * 10) / 10, std::round(p.y() * 10) / 10});
        zero.append(QJsonArray{0, 0});
    }
    return {{"ty", "sh"}, {"ks", fixed(QJsonObject{{"c", closed}, {"v", v}, {"i", zero}, {"o", zero}})}};
}

static QJsonObject stroke(const QColor &c, double width, double opacity)
{
    return {{"ty", "st"}, {"c", fixed(color(c))}, {"o", fixed(opacity)}, {"w", fixed(width)},
            {"lc", 2}, {"lj", 2}, {"ml", 4}};
}

static QJsonObject transform()
{
    return {{"ty", "tr"}, {"p", fixed(QJsonArray{0, 0})}, {"a", fixed(QJsonArray{0, 0})},
            {"s", fixed(QJsonArray{100, 100})}, {"r", fixed(0)}, {"o", fixed(100)}};
}

static QJsonObject layer(const QJsonArray &items, int in, int out, const QJsonValue &opacity = 100)
{
    const QJsonObject group{{"ty", "gr"}, {"it", items}};
    const QJsonObject ks{{"o", opacity.isObject() ? opacity : fixed(opacity)},
                         {"r", fixed(0)},
                         {"p", fixed(QJsonArray{0, 0, 0})},
                         {"a", fixed(QJsonArray{0, 0, 0})},
                         {"s", fixed(QJsonArray{100, 100, 100})}};
    return {{"ddd", 0}, {"ty", 4}, {"sr", 1}, {"ks", ks}, {"ao", 0}, {"shapes", QJsonArray{group}},
            {"ip", in}, {"op", out}, {"st", 0}, {"bm", 0}};
}

static QColor lighter(const QColor &c, double towardsWhite)
{
    return QColor::fromRgbF(c.redF() + (1 - c.redF()) * towardsWhite,
                            c.greenF() + (1 - c.greenF()) * towardsWhite,
                            c.blueF() + (1 - c.blueF()) * towardsWhite);
}

static double uniform(QRandomGenerator &rng, double a, double b)
{
    return a + (b - a) * rng.generateDouble();
}

static void electric(QJsonArray &layers, const QList<QPolygonF> &outlines, double unit,
                     const QColor &tint, quint32 seed, int frames)
{
    QRandomGenerator rng(seed);
    const QColor core = lighter(tint, 0.85);
    // A flickering glow along the whole outline.
    for (const auto &outline : outlines) {
        QJsonArray keys;
        for (int f = 0; f < frames; f += 2)
            keys.append(QJsonObject{{"t", f},
                                    {"s", QJsonArray{60 + 40 * std::sin(f * 1.9) * std::sin(f * 0.7)}},
                                    {"h", 1}});
        layers.append(layer({path(outline, true), stroke(tint, 44 * unit, 9),
                             stroke(tint, 24 * unit, 16), stroke(tint, 10 * unit, 30), transform()},
                            0, frames, QJsonObject{{"a", 1}, {"k", keys}}));
    }
    // Bolts: jagged pieces of the outline that flash for a few frames.
    QVector<double> weights;
    double total = 0;
    for (const auto &outline : outlines) {
        total += outline.size();
        weights << total;
    }
    const int bolts = 100;
    for (int i = 0; i < bolts; ++i) {
        const int born = i * frames / bolts;
        const int life = QList<int>{2, 3, 3, 4}.at(rng.bounded(4));
        const double pick = uniform(rng, 0, total);
        int which = 0;
        while (which < weights.size() - 1 && weights[which] < pick)
            ++which;
        const QPolygonF &outline = outlines[which];
        const int n = outline.size();
        const double spacing = length(outline) / n;
        const int span = std::min(n / 2, int(uniform(rng, 80, 200) * unit / spacing));
        // A kink every ~16 px of the frame, pushed alternately out and in.
        const int step = std::max(1, int(std::lround(16 * unit / spacing)));
        if (span < 2 * step)
            continue;
        const int start = rng.bounded(n);
        double side = rng.bounded(2) ? 1.0 : -1.0;
        QPolygonF bolt;
        for (int k = 0; k <= span; k += step) {
            const QPointF p = outline[(start + k) % n];
            const QPointF q = outline[(start + k + 2) % n];
            QPointF t = q - p;
            const double len = std::hypot(t.x(), t.y());
            t = len > 0 ? t / len : QPointF(1, 0);
            const QPointF normal(-t.y(), t.x());
            const bool end = k == 0 || k + step > span;
            if (rng.bounded(10) < 7)
                side = -side;
            bolt << p + normal * (end ? 0.0 : side * uniform(rng, 4, 24) * unit);
        }
        const QJsonArray items{path(bolt, false), stroke(tint, 26 * unit, 20),
                               stroke(tint, 12 * unit, 50), stroke(core, 4 * unit, 100), transform()};
        layers.append(layer(items, born, std::min(frames, born + life)));
        if (born + life > frames) // wraps round the loop
            layers.append(layer(items, 0, born + life - frames));
    }
}

static void neon(QJsonArray &layers, const QList<QPolygonF> &outlines, double unit,
                 const QColor &tint, int frames)
{
    const QColor white = lighter(tint, 0.85);
    for (const auto &outline : outlines) {
        layers.append(layer({path(outline, true), stroke(tint, 40 * unit, 10),
                             stroke(tint, 20 * unit, 22), stroke(tint, 8 * unit, 60),
                             stroke(white, 3 * unit, 90), transform()},
                            0, frames));
        // Two bright comets chase round the line.
        for (int comet = 0; comet < 2; ++comet) {
            const QJsonObject offset{
                {"a", 1},
                {"k", QJsonArray{QJsonObject{{"t", 0},
                                             {"s", QJsonArray{comet * 180}},
                                             {"i", QJsonObject{{"x", QJsonArray{1}}, {"y", QJsonArray{1}}}},
                                             {"o", QJsonObject{{"x", QJsonArray{0}}, {"y", QJsonArray{0}}}}},
                                 QJsonObject{{"t", frames}, {"s", QJsonArray{comet * 180 + 360}}}}}};
            const struct
            {
                double width, opacity, length;
                bool core;
            } passes[] = {{60, 18, 14, false}, {30, 35, 12, false}, {14, 70, 10, false}, {6, 100, 8, true}};
            for (const auto &pass : passes) {
                const QJsonObject trim{{"ty", "tm"}, {"s", fixed(0)}, {"e", fixed(pass.length)},
                                       {"o", offset}, {"m", 1}};
                layers.append(layer({path(outline, true), trim,
                                     stroke(pass.core ? white : tint, pass.width * unit, pass.opacity),
                                     transform()},
                                    0, frames));
            }
        }
    }
}

static QJsonObject fill(const QColor &c, double opacity)
{
    return {{"ty", "fl"}, {"c", fixed(color(c))}, {"o", fixed(opacity)}, {"r", 1}};
}

// A flame: a closed teardrop from a base `width` wide at `base` to a tip
// `height` away along `dir` (unit vector), bent sideways by `bend`.
static QPolygonF flame(QPointF base, QPointF dir, double width, double height, double bend)
{
    const QPointF side(-dir.y(), dir.x());
    QPolygonF shape;
    const int n = 7;
    for (int k = 0; k <= n; ++k) { // left edge, base to tip
        const double t = double(k) / n;
        const double half = width / 2 * std::sqrt(1.0 - t) * (0.75 + 0.55 * std::sin(M_PI * t * 0.8));
        shape << base + dir * (height * t) + side * (-half + bend * t * t);
    }
    for (int k = n - 1; k >= 0; --k) { // right edge, tip to base
        const double t = double(k) / n;
        const double half = width / 2 * std::sqrt(1.0 - t) * (0.75 + 0.55 * std::sin(M_PI * t * 0.8));
        shape << base + dir * (height * t) + side * (half + bend * t * t);
    }
    return shape;
}

// Flames licking up from the outline: a warm glow under teardrop flames
// that rise outwards, sway and die out, each living a few frames of the
// loop (outer flame in the colour, a hotter inside, a near-white core).
static void fire(QJsonArray &layers, const QList<QPolygonF> &outlines, double unit,
                 const QColor &tint, quint32 seed, int frames)
{
    QRandomGenerator rng(seed);
    const QColor hot = lighter(tint, 0.55), core = lighter(tint, 0.9);
    const QColor deep = QColor::fromRgbF(tint.redF() * 0.75, tint.greenF() * 0.45, tint.blueF() * 0.45);
    for (const auto &outline : outlines) {
        QJsonArray keys;
        for (int f = 0; f < frames; f += 2)
            keys.append(QJsonObject{{"t", f},
                                    {"s", QJsonArray{75 + 25 * std::sin(f * 1.3) * std::sin(f * 0.45)}},
                                    {"h", 1}});
        layers.append(layer({path(outline, true), stroke(deep, 60 * unit, 16), stroke(tint, 30 * unit, 32),
                             stroke(hot, 9 * unit, 90), transform()},
                            0, frames, QJsonObject{{"a", 1}, {"k", keys}}));
    }
    QVector<double> weights;
    double total = 0;
    QPointF middle;
    int points = 0;
    for (const auto &outline : outlines) {
        total += length(outline);
        weights << total;
        for (const auto &p : outline) {
            middle += p;
            ++points;
        }
    }
    if (points)
        middle /= points;
    const int count = 170;
    for (int i = 0; i < count; ++i) {
        const int born = i * frames / count;
        const int life = 7 + rng.bounded(7);
        const double pick = uniform(rng, 0, total);
        int which = 0;
        while (which < weights.size() - 1 && weights[which] < pick)
            ++which;
        const QPolygonF &outline = outlines[which];
        const int at = rng.bounded(outline.size());
        const QPointF base = outline[at];
        // Rises upwards, leaning out of the picture.
        QPointF out = base - middle;
        const double len = std::hypot(out.x(), out.y());
        out = len > 0 ? out / len : QPointF(0, -1);
        QPointF dir = out * 0.45 + QPointF(0, -1);
        dir /= std::hypot(dir.x(), dir.y());
        const double height = uniform(rng, 80, 190) * unit, width = uniform(rng, 34, 64) * unit;
        const double bend = uniform(rng, -0.35, 0.35) * height;
        const QJsonArray items{
            QJsonObject{{"ty", "gr"}, {"it", QJsonArray{QJsonObject(path(flame(base, dir, width, height, bend), true)),
                                                     fill(tint, 70), transform()}}},
            QJsonObject{{"ty", "gr"},
                        {"it", QJsonArray{path(flame(base, dir, width * 0.6, height * 0.62, bend * 0.6), true),
                                          fill(hot, 90), transform()}}},
            QJsonObject{{"ty", "gr"},
                        {"it", QJsonArray{path(flame(base, dir, width * 0.28, height * 0.3, bend * 0.3), true),
                                          fill(core, 95), transform()}}},
        };
        // Lottie draws the first item on top: put the core first.
        const QJsonArray ordered{items[2], items[1], items[0], transform()};
        const int end = born + life;
        const QJsonObject opacity{
            {"a", 1},
            {"k", QJsonArray{QJsonObject{{"t", born}, {"s", QJsonArray{0}}},
                             QJsonObject{{"t", born + 2}, {"s", QJsonArray{100}}},
                             QJsonObject{{"t", end}, {"s", QJsonArray{0}}}}}};
        if (end <= frames) {
            layers.append(layer(ordered, born, end, opacity));
        } else { // wraps round the loop: two plain pieces
            layers.append(layer(ordered, born, frames, 85));
            layers.append(layer(ordered, 0, end - frames, 45));
        }
    }
}

static QJsonObject colorKeys(const QList<QColor> &colors, int frames)
{
    QJsonArray keys;
    for (int i = 0; i <= colors.size(); ++i)
        keys.append(QJsonObject{{"t", frames * i / colors.size()},
                                {"s", color(colors.at(i % colors.size()))},
                                {"i", QJsonObject{{"x", QJsonArray{1}}, {"y", QJsonArray{1}}}},
                                {"o", QJsonObject{{"x", QJsonArray{0}}, {"y", QJsonArray{0}}}}});
    return {{"a", 1}, {"k", keys}};
}

// Gaming-keyboard RGB: the line and its glow cycle through the rainbow.
static void rgb(QJsonArray &layers, const QList<QPolygonF> &outlines, double unit, int frames)
{
    QList<QColor> hues;
    for (int h = 0; h < 360; h += 45)
        hues << QColor::fromHsv(h, 230, 255);
    const QJsonObject cycle = colorKeys(hues, frames);
    for (const auto &outline : outlines) {
        QJsonArray items{path(outline, true)};
        for (const auto &pass : {std::pair<double, int>{40, 12}, {20, 28}, {8, 70}}) {
            QJsonObject st = stroke(Qt::white, pass.first * unit, pass.second);
            st["c"] = cycle;
            items.append(st);
        }
        items.append(stroke(QColor(255, 255, 255), 2.5 * unit, 85));
        items.append(transform());
        layers.append(layer(items, 0, frames));
    }
}

// A heartbeat: the line thumps twice and a ring of light spreads out of it.
static void pulse(QJsonArray &layers, const QList<QPolygonF> &outlines, double unit,
                  const QColor &tint, int frames)
{
    const QColor white = lighter(tint, 0.85);
    auto beat = [&](double low, double high) {
        QJsonArray keys;
        const int marks[] = {0, 4, 9, 13, 20, frames};
        const double values[] = {low, high, low, high * 0.8, low, low};
        for (int i = 0; i < 6; ++i)
            keys.append(QJsonObject{{"t", marks[i]}, {"s", QJsonArray{values[i]}},
                                    {"i", QJsonObject{{"x", QJsonArray{0.4}}, {"y", QJsonArray{1}}}},
                                    {"o", QJsonObject{{"x", QJsonArray{0.6}}, {"y", QJsonArray{0}}}}});
        return QJsonObject{{"a", 1}, {"k", keys}};
    };
    for (const auto &outline : outlines) {
        QJsonObject wide = stroke(tint, 50 * unit, 10);
        wide["w"] = beat(36 * unit, 90 * unit);
        wide["o"] = beat(8, 18);
        QJsonObject glow = stroke(tint, 28 * unit, 20);
        glow["w"] = beat(20 * unit, 44 * unit);
        glow["o"] = beat(14, 30);
        QJsonObject line = stroke(tint, 8 * unit, 80);
        line["w"] = beat(7 * unit, 13 * unit);
        layers.append(layer({path(outline, true), wide, glow, line, stroke(white, 3 * unit, 95), transform()}, 0,
                            frames));
    }
}

QJsonObject lottie(const QList<QPolygonF> &outlines, const QSize &frameSize, const Style &style,
                   quint32 seed)
{
    const bool isNeon = style.id == QLatin1String("neon");
    const int frames = isNeon ? 75 : style.id == QLatin1String("rgb") ? 100 : 50;
    const double unit = frameSize.height() / 1080.0; // sizes are tuned at 1080p
    QJsonArray layers;
    if (isNeon)
        neon(layers, outlines, unit, style.color, frames);
    else if (style.id == QLatin1String("fire"))
        fire(layers, outlines, unit, style.color, seed, frames);
    else if (style.id == QLatin1String("rgb"))
        rgb(layers, outlines, unit, frames);
    else if (style.id == QLatin1String("pulse"))
        pulse(layers, outlines, unit, style.color, frames);
    else
        electric(layers, outlines, unit, style.color, seed, frames);
    // Lottie draws the first layer on top: keep the glow under the bolts.
    QJsonArray ordered;
    for (int i = layers.size() - 1; i >= 0; --i) {
        QJsonObject l = layers.at(i).toObject();
        l["ind"] = ordered.size() + 1;
        ordered.append(l);
    }
    return {{"v", "5.7.0"}, {"fr", kFps}, {"ip", 0}, {"op", frames}, {"w", frameSize.width()},
            {"h", frameSize.height()}, {"nm", style.name}, {"ddd", 0}, {"assets", QJsonArray()},
            {"layers", ordered}, {"markers", QJsonArray()}};
}

static QString save(const QList<QPolygonF> &mapped, const QSize &frameSize, const QString &styleKey,
                    const QString &baseName, QString *error)
{
    const Style style = styleFor(styleKey);
    const QByteArray json = QJsonDocument(lottie(mapped, frameSize, style)).toJson(QJsonDocument::Compact);

    // Named after the picture and the style; the hash keeps a changed
    // picture from reusing an old copy in the project.
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(json);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                        + QStringLiteral("/outlines");
    QDir().mkpath(dir);
    const QString name = QStringLiteral("%1 %2 %3.json")
                             .arg(baseName,
                                  style.name.isEmpty() ? style.id : style.name,
                                  QString::fromLatin1(hash.result().toHex().left(8)));
    const QString path = QDir(dir).filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(json) != json.size()) {
        if (error)
            *error = QCoreApplication::translate("AnimatedOutline", "Could not write %1").arg(path);
        return {};
    }
    return path;
}

QString write(const QString &imagePath, const QString &styleKey, const QSize &frameSize,
              QString *error)
{
    QImageReader reader(imagePath);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull()) {
        if (error)
            *error = QCoreApplication::translate("AnimatedOutline",
                                                 "Select a picture clip (a PNG logo or a cut-out "
                                                 "character works best).");
        return {};
    }
    const QList<QPolygonF> found = outlines(image);
    if (found.isEmpty()) {
        if (error)
            *error = QCoreApplication::translate("AnimatedOutline", "The picture is fully transparent.");
        return {};
    }
    const QRectF placed = fittedRect(image.size(), frameSize);
    const double s = placed.width() / image.width();
    QList<QPolygonF> mapped;
    for (const auto &polygon : found) {
        QPolygonF m;
        m.reserve(polygon.size());
        for (const auto &p : polygon)
            m << placed.topLeft() + p * s;
        // About one point every 4 pixels of the frame keeps the file small.
        mapped << resample(m, 4.0 * frameSize.height() / 1080.0);
    }
    return save(mapped, frameSize, styleKey, QFileInfo(imagePath).completeBaseName(), error);
}

QString writeFrameEdge(const QString &styleKey, const QSize &frameSize, QString *error)
{
    const double inset = 10.0 * frameSize.height() / 1080.0;
    const QRectF edge = QRectF(QPointF(0, 0), QSizeF(frameSize)).adjusted(inset, inset, -inset, -inset);
    QPolygonF rect;
    rect << edge.topLeft() << edge.topRight() << edge.bottomRight() << edge.bottomLeft();
    return save({resample(rect, 4.0 * frameSize.height() / 1080.0)}, frameSize, styleKey,
                QStringLiteral("frame edge"), error);
}

} // namespace AnimatedOutline
