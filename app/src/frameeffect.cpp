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

#include "frameeffect.h"

#include "animatedoutline.h"
#include "docks/elementsdock.h"
#include "mltcontroller.h"

#include <QDir>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QFile>
#include <QImageReader>
#include <QJsonArray>
#include <algorithm>

#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#include <MltFilter.h>
#include <MltProducer.h>

namespace FrameEffect {

const char *kMime = "application/x-pattistudio-frame";
const char *kFilterId = "pattistudioFrame";

static QString styleOf(const QString &key)
{
    return key.startsWith(QLatin1String("outline:")) ? key.mid(8) : QString();
}

QString nameOf(const QString &key)
{
    if (key.startsWith(QLatin1String("overlay:")))
        return QFileInfo(key.mid(8)).completeBaseName();
    return AnimatedOutline::styleFor(styleOf(key)).name;
}

QString lottieForLayer(const QString &key)
{
    if (key.startsWith(QLatin1String("overlay:")))
        return key.mid(8);
    // An outline over the whole video is the matching border overlay; the
    // styles without one draw round the edge of the frame.
    const QString id = AnimatedOutline::styleFor(styleOf(key)).id;
    if (id == QLatin1String("neon") || id == QLatin1String("electric"))
        return QDir(ElementsDock::overlaysDir())
            .filePath(id == QLatin1String("neon") ? QStringLiteral("Neon Border.json")
                                                  : QStringLiteral("Electric Border.json"));
    QSize frame(MLT.profile().width(), MLT.profile().height());
    if (frame.width() > 1280 || frame.height() > 1280)
        frame.scale(1280, 1280, Qt::KeepAspectRatio);
    return AnimatedOutline::writeFrameEdge(styleOf(key), frame, nullptr);
}

// Patti'studio: a frame drawn on a clip goes through MLT's watermark
// filter, whose cost follows the size of the animation's canvas, not of the
// picture (owner report 2026-12-16: a frame made the preview stutter). On
// a canvas at most this wide a soft neon or lightning line looks nearly the
// same and a frame costs about a third of the time (measured with melt).
static const int kClipCanvas = 640;

static QSize clipCanvas(QSize size)
{
    if (size.width() > kClipCanvas || size.height() > kClipCanvas)
        size.scale(kClipCanvas, kClipCanvas, Qt::KeepAspectRatio);
    return size;
}

// The same animation on a smaller canvas: the original layers become one
// scaled precomposition.
static QString smallCanvas(const QString &lottiePath)
{
    QFile file(lottiePath);
    if (!file.open(QIODevice::ReadOnly))
        return lottiePath;
    const QByteArray data = file.readAll();
    QJsonObject root = QJsonDocument::fromJson(data).object();
    const int w = root.value(QLatin1String("w")).toInt(), h = root.value(QLatin1String("h")).toInt();
    const QSize small = clipCanvas(QSize(w, h));
    if (w <= 0 || h <= 0 || small == QSize(w, h))
        return lottiePath;
    const double scale = 100.0 * small.width() / w;
    const double end = root.value(QLatin1String("op")).toDouble();
    QJsonArray assets = root.value(QLatin1String("assets")).toArray();
    // Patti'studio (owner report 2026-12-17: Neon Border on a PNG closed the
    // app): the bundled overlays are already one precomposition called
    // "pattistudio-full" (scripts/elements/shrink_canvas.py). Reusing that id
    // made the new precomposition contain itself, and the renderer recursed
    // until it crashed. Give this one its own id.
    QString id = QStringLiteral("pattistudio-clip");
    for (int n = 2; std::any_of(assets.begin(), assets.end(), [&](const QJsonValue &a) {
             return a.toObject().value(QLatin1String("id")).toString() == id;
         });
         ++n)
        id = QStringLiteral("pattistudio-clip-%1").arg(n);
    assets.append(QJsonObject{{"id", id},
                              {"w", w},
                              {"h", h},
                              {"layers", root.value(QLatin1String("layers"))}});
    auto still = [](const QJsonValue &v) { return QJsonObject{{"a", 0}, {"k", v}}; };
    const QJsonObject transform{{"o", still(100)},
                                {"r", still(0)},
                                {"p", still(QJsonArray{0, 0, 0})},
                                {"a", still(QJsonArray{0, 0, 0})},
                                {"s", still(QJsonArray{scale, scale, 100})}};
    const QJsonObject layer{{"ddd", 0}, {"ind", 1}, {"ty", 0}, {"nm", "frame"},
                            {"refId", id}, {"sr", 1}, {"ks", transform},
                            {"ao", 0}, {"w", w}, {"h", h}, {"ip", 0}, {"op", end},
                            {"st", 0}, {"bm", 0}};
    root.insert(QLatin1String("w"), small.width());
    root.insert(QLatin1String("h"), small.height());
    root.insert(QLatin1String("assets"), assets);
    root.insert(QLatin1String("layers"), QJsonArray{layer});
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(json);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                        + QStringLiteral("/outlines");
    QDir().mkpath(dir);
    const QString out = QDir(dir).filePath(
        QStringLiteral("%1 %2.json")
            .arg(QFileInfo(lottiePath).completeBaseName(),
                 QString::fromLatin1(hash.result().toHex().left(8))));
    QFile save(out);
    if (!save.open(QIODevice::WriteOnly) || save.write(json) != json.size())
        return lottiePath;
    return out;
}

QString lottieForClip(const QString &key, Mlt::Producer &clip, QString *error)
{
    if (key.startsWith(QLatin1String("overlay:")))
        return smallCanvas(key.mid(8));
    QString resource = QString::fromUtf8(clip.get("resource"));
    if (clip.is_cut()) {
        Mlt::Producer parent(clip.parent());
        resource = QString::fromUtf8(parent.get("resource"));
    }
    // Patti'studio: the frame is drawn on the picture at its own size (a
    // Size, Position & Rotate filter after it places both), so outline the
    // picture in its own proportions.
    QSize frame(MLT.profile().width(), MLT.profile().height());
    const QSize imageSize = QImageReader(resource).size();
    if (imageSize.isValid())
        frame = imageSize;
    frame = clipCanvas(frame);
    QString path = AnimatedOutline::write(resource, styleOf(key), frame, error);
    if (path.isEmpty()) // a video or a colour: round the edge of the picture
        path = AnimatedOutline::writeFrameEdge(styleOf(key), frame, error);
    return path;
}

QString filterXml(const QString &lottiePath, const QString &name, bool withTransform)
{
    Mlt::Producer holder(MLT.profile(), "color:black");
    Mlt::Filter filter(MLT.profile(), "watermark");
    filter.set("resource", lottiePath.toUtf8().constData());
    filter.set("producer.eof", "loop");
    filter.set("composite.fill", 1);
    filter.set("composite.distort", 1);
    filter.set("shotcut:filter", kFilterId);
    filter.set("pattistudio:frameName", name.toUtf8().constData());
    holder.attach(filter);
    if (withTransform) {
        // Without it the picture is letterboxed to the screen first and the
        // frame goes round the whole screen.
        Mlt::Filter transform(MLT.profile(), "affine");
        transform.set("shotcut:filter", "affineSizePosition");
        transform.set("background", "color:#00000000");
        transform.set("transition.fill", 1);
        transform.set("transition.distort", 0);
        transform.set("transition.valign", "middle");
        transform.set("transition.halign", "center");
        transform.set("transition.threads", 0);
        transform.set("transition.b_alpha", 0);
        transform.set("transition.rect", 0., 0., double(MLT.profile().width()),
                      double(MLT.profile().height()), 1.);
        holder.attach(transform);
    }
    holder.set("shotcut:filtersClipboard", 1);
    return MLT.XML(&holder);
}

bool movesPicture(Mlt::Service &filter)
{
    const QByteArray service(filter.get("mlt_service"));
    return service == "affine" || service == "qtblend" || service == "frei0r.c0rners"
           || service == "frei0r.scale0tilt" || service == "dance";
}

} // namespace FrameEffect
