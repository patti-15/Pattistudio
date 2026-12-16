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

#include <algorithm>
#include <cmath>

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
    // Already transparent somewhere: leave it.
    for (int y = 0; y < image.height(); y += std::max(1, image.height() / 64)) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); x += std::max(1, image.width() / 64))
            if (qAlpha(line[x]) < 250)
                return image;
    }
    // Only a dark border is a background to key out.
    double border = 0;
    int count = 0;
    auto sample = [&](int x, int y) {
        const QRgb p = image.pixel(x, y);
        border += std::max({qRed(p), qGreen(p), qBlue(p)});
        ++count;
    };
    for (int x = 0; x < image.width(); x += std::max(1, image.width() / 50)) {
        sample(x, 0);
        sample(x, image.height() - 1);
    }
    for (int y = 0; y < image.height(); y += std::max(1, image.height() / 50)) {
        sample(0, y);
        sample(image.width() - 1, y);
    }
    const double background = count ? border / count : 255;
    if (background > 70)
        return image;
    // Brightness above the background becomes opacity; the colour is
    // brightened back so glows keep their look over any video.
    const double low = background + 12, high = background + 110;
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb p = line[x];
            const double v = std::max({qRed(p), qGreen(p), qBlue(p)});
            const double t = std::clamp((v - low) / (high - low), 0.0, 1.0);
            const double alpha = t * t * (3 - 2 * t);
            if (alpha <= 0) {
                line[x] = qRgba(0, 0, 0, 0);
                continue;
            }
            const double gain = std::min(1.0 / alpha, 255.0 / std::max(1.0, v));
            auto lift = [gain](int c) { return int(std::min(255.0, c * gain)); };
            line[x] = qRgba(lift(qRed(p)), lift(qGreen(p)), lift(qBlue(p)), int(255 * alpha));
        }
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
    const QImage result = keyed(logo);
    if (result == logo.convertToFormat(QImage::Format_ARGB32))
        return logoPath; // nothing keyed

    QFile source(logoPath);
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (source.open(QIODevice::ReadOnly))
        hash.addData(&source);
    const QString out = QDir(folder()).filePath(
        QStringLiteral("logo-%1.png").arg(QString::fromLatin1(hash.result().toHex().left(10))));
    QDir().mkpath(folder());
    if (!QFileInfo::exists(out) && !result.save(out, "PNG"))
        return logoPath;
    return out;
}

} // namespace BrandLogo
