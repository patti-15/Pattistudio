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

#include "brandlogo.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRect>

#include <algorithm>
#include <cmath>
#include <vector>

namespace BrandLogo {

static QString folder()
{
    const auto root = qEnvironmentVariable("LOCALAPPDATA", QDir::homePath() + "/AppData/Local");
    return QDir(root).filePath(QStringLiteral("PattiCreative"));
}

QString path()
{
    QFile file(QDir(folder()).filePath(QStringLiteral("brand.json")));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QString logo = QJsonDocument::fromJson(file.readAll()).object().value("logo").toString();
    return !logo.isEmpty() && QFileInfo::exists(logo) ? logo : QString();
}

void setPath(const QString &logo)
{
    QDir().mkpath(folder());
    QFile file(QDir(folder()).filePath(QStringLiteral("brand.json")));
    QJsonObject data;
    if (file.open(QIODevice::ReadOnly)) {
        data = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
    }
    data["logo"] = QDir::toNativeSeparators(logo);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(QJsonDocument(data).toJson());
}

QImage keyed(const QImage &source)
{
    QImage image = source.convertToFormat(QImage::Format_ARGB32);
    if (image.isNull())
        return image;
    const int w = image.width(), h = image.height();
    // Already transparent somewhere: leave it.
    for (int y = 0; y < h; y += std::max(1, h / 64)) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < w; x += std::max(1, w / 64))
            if (qAlpha(line[x]) < 250)
                return image;
    }
    // The background is the colour of the border, if the border is plain.
    std::vector<QRgb> border;
    for (int x = 0; x < w; ++x) {
        border.push_back(image.pixel(x, 0));
        border.push_back(image.pixel(x, h - 1));
    }
    for (int y = 0; y < h; ++y) {
        border.push_back(image.pixel(0, y));
        border.push_back(image.pixel(w - 1, y));
    }
    auto median = [&border](int (*channel)(QRgb)) {
        std::vector<int> values;
        values.reserve(border.size());
        for (const QRgb p : border)
            values.push_back(channel(p));
        std::nth_element(values.begin(), values.begin() + values.size() / 2, values.end());
        return values[values.size() / 2];
    };
    const int br = median(qRed), bg = median(qGreen), bb = median(qBlue);
    auto distance = [br, bg, bb](QRgb p) {
        return std::max({std::abs(qRed(p) - br), std::abs(qGreen(p) - bg), std::abs(qBlue(p) - bb)});
    };
    constexpr int kHard = 40; // this close to the background: background
    const auto plain = std::count_if(border.begin(), border.end(), [&](QRgb p) {
        return distance(p) <= kHard;
    });
    if (plain < qsizetype(border.size() * 0.85))
        return image; // a photo or a busy border: not a logo background

    // How opaque a pixel must be to show its colour over the background.
    auto opacity = [br, bg, bb](QRgb p) {
        auto part = [](int c, int back) {
            if (c > back)
                return double(c - back) / std::max(1, 255 - back);
            if (c < back)
                return double(back - c) / std::max(1, back);
            return 0.0;
        };
        return std::max({part(qRed(p), br), part(qGreen(p), bg), part(qBlue(p), bb)});
    };
    constexpr double kSolid = 0.9; // the logo itself starts here
    constexpr int kSmooth = 28;    // glows fade smoothly; logo edges are sharp

    // Only the background reachable from the border goes, together with
    // glows fading into it, so dark parts inside the logo stay solid.
    std::vector<quint8> seen(size_t(w) * h, 0);
    std::vector<int> queue;
    auto visit = [&](int x, int y, QRgb from) {
        const size_t i = size_t(y) * w + x;
        if (seen[i])
            return;
        const QRgb p = image.pixel(x, y);
        const int step = std::max({std::abs(qRed(p) - qRed(from)),
                                   std::abs(qGreen(p) - qGreen(from)),
                                   std::abs(qBlue(p) - qBlue(from))});
        if (distance(p) > kHard && (step > kSmooth || opacity(p) >= kSolid))
            return;
        seen[i] = 1;
        queue.push_back(int(i));
    };
    const QRgb background = qRgb(br, bg, bb);
    for (int x = 0; x < w; ++x) {
        visit(x, 0, background);
        visit(x, h - 1, background);
    }
    for (int y = 0; y < h; ++y) {
        visit(0, y, background);
        visit(w - 1, y, background);
    }
    for (size_t head = 0; head < queue.size(); ++head) {
        const int x = queue[head] % w, y = queue[head] / w;
        const QRgb p = image.pixel(x, y);
        if (x > 0)
            visit(x - 1, y, p);
        if (x + 1 < w)
            visit(x + 1, y, p);
        if (y > 0)
            visit(x, y - 1, p);
        if (y + 1 < h)
            visit(x, y + 1, p);
    }
    if (queue.size() > size_t(w) * h * 0.97)
        return image; // all background: nothing to key

    const bool darkPlain = std::max({br, bg, bb}) <= 40
                           && std::max({br, bg, bb}) - std::min({br, bg, bb}) <= 10;
    for (const int i : queue) {
        QRgb &p = reinterpret_cast<QRgb *>(image.scanLine(i / w))[i % w];
        double alpha = opacity(p) * std::clamp((distance(p) - 8) / 12.0, 0.0, 1.0); // noise stays out
        if (darkPlain) {
            // A dark grey vignette or spotlight behind the logo is background
            // too; coloured glows are not.
            const int chroma = std::max({qRed(p), qGreen(p), qBlue(p)})
                               - std::min({qRed(p), qGreen(p), qBlue(p)});
            const int value = std::max({qRed(p), qGreen(p), qBlue(p)});
            if (chroma <= 14 && value <= 90)
                alpha *= std::clamp((value - 70) / 20.0, 0.0, 1.0);
        }
        if (alpha <= 0.02) {
            p = qRgba(0, 0, 0, 0);
            continue;
        }
        // Take the background out of the colour, so a glow keeps its own
        // colour over any video instead of a dark or light fringe.
        auto clean = [alpha](int c, int back) {
            return std::clamp(int(std::lround(back + (c - back) / alpha)), 0, 255);
        };
        p = qRgba(clean(qRed(p), br), clean(qGreen(p), bg), clean(qBlue(p), bb), int(std::lround(255 * alpha)));
    }
    return image;
}

QString preparedFile(const QString &logoPath)
{
    QImageReader reader(logoPath);
    reader.setAutoTransform(true);
    const QImage logo = reader.read();
    if (logo.isNull())
        return {};
    QImage result = keyed(logo);
    if (result == logo.convertToFormat(QImage::Format_ARGB32))
        return logoPath; // nothing keyed
    // Trim the empty space the background left, so the animations size the
    // logo itself and not the old canvas around it.
    int left = result.width(), top = result.height(), right = -1, bottom = -1;
    for (int y = 0; y < result.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(result.constScanLine(y));
        for (int x = 0; x < result.width(); ++x) {
            if (qAlpha(line[x]) > 8) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    if (right >= left && bottom >= top) {
        const int pad = std::max(right - left, bottom - top) / 40;
        result = result.copy(QRect(QPoint(left, top), QPoint(right, bottom))
                                 .adjusted(-pad, -pad, pad, pad)
                                 .intersected(result.rect()));
    }

    QFile source(logoPath);
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (source.open(QIODevice::ReadOnly))
        hash.addData(&source);
    const QString out = QDir(folder()).filePath(
        QStringLiteral("logo-%1-k3.png").arg(QString::fromLatin1(hash.result().toHex().left(10))));
    QDir().mkpath(folder());
    if (!QFileInfo::exists(out) && !result.save(out, "PNG"))
        return logoPath;
    return out;
}

} // namespace BrandLogo
