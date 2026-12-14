// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: a scoreboard is one XML producer. A still holds each score,
// with short transparent image sequences only at score changes.
#include "statcard.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImageWriter>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QThreadPool>
#include <QXmlStreamWriter>
#include <atomic>
#include <cmath>
#include <iterator>
#include <numeric>

namespace StatCard {

static QByteArray digest(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().left(32);
}

QString scoreboardResource(const Card &card, const QSize &size, double fps, const QString &root)
{
    if (size.isEmpty() || !std::isfinite(fps) || fps < 1 || fps > 1000)
        return {};
    const auto json = card.toJson();
    auto style = json;
    for (const auto key : {"scoreA", "scoreB", "scores", "durationSeconds"})
        style.remove(key);
    QByteArray key = QJsonDocument(style).toJson(QJsonDocument::Compact);
    for (const auto &icon : {card.iconA, card.iconB, card.panelImage}) {
        QFileInfo file(icon);
        if (file.isFile())
            key += QByteArray::number(file.lastModified().toMSecsSinceEpoch());
    }
    key += QByteArray::number(size.width()) + 'x' + QByteArray::number(size.height())
           + '@' + QByteArray::number(fps, 'f', 6) + "/board1";
    QDir dir(QDir(root).filePath(QString::fromLatin1(digest(key))));
    if (!dir.mkpath("."))
        return {};
    // Round only at the project boundary. Never move a score back to the
    // preceding frame to align it with the lower animation sample rate.
    QMap<int, Score> events;
    events[0] = card.scoreAt(0);
    for (auto i = card.scores.cbegin(); i != card.scores.cend(); ++i) {
        if (i.key() <= 86400000000LL)
            events[qRound(i.key() * fps / 1000000.0)] = i.value();
    }
    const int end = qMax(events.lastKey() + 1,
                         qRound(qBound(7200.0, card.durationSeconds, 86400.0) * fps));
    struct Part { QString file; int length; int repeat; };
    QList<Part> parts;
    QThreadPool pool;
    pool.setMaxThreadCount(qBound(1, QThread::idealThreadCount() - 1, 4));
    std::atomic<bool> failed{false};
    QSet<QString> queued;
    auto schedule = [&](const QString &file, Score old, Score now, double time) {
        const QString path = dir.filePath(file);
        if (queued.contains(path) || QFileInfo(path).size() > 0)
            return;
        queued.insert(path);
        pool.start([&, path, old, now, time]() {
            Card snapshot = card;
            snapshot.scores.clear();
            snapshot.setScore(0, old);
            if (old != now)
                snapshot.setScore(1, now);
            QSaveFile out(path);
            QImageWriter writer(&out, "png");
            writer.setQuality(88);
            if (!out.open(QIODevice::WriteOnly) || !writer.write(renderFrame(snapshot, size, time + 0.000001))
                || !out.commit())
                failed = true;
        });
    };
    const int repeat = qMax(1, qRound(fps / 30));
    Score previous = events.first();
    for (auto it = events.cbegin(); it != events.cend(); ++it) {
        const auto next = std::next(it);
        const int length = (next == events.cend() ? end : next.key()) - it.key();
        const Score now = it.value();
        const QString id = QStringLiteral("s%1_%2").arg(now.first).arg(now.second);
        int animated = 0;
        if (previous != now && (card.scoreMotion != "cut" || card.scoreFlash
                                || card.valueStyle.effect == "shine")) {
            animated = qMin(length, int(std::ceil(card.scoreSeconds * fps)));
            const QString prefix = QStringLiteral("a%1_%2_").arg(previous.first).arg(previous.second)
                                   + id + '_';
            for (int f = 0; f < animated; f += repeat) {
                const auto file = prefix + QStringLiteral("%1.png").arg(f / repeat, 4, 10, QChar('0'));
                schedule(file, previous, now, f / fps);
            }
            parts.append({prefix + "%04d.png", animated, repeat});
        }
        if (length > animated) {
            const auto file = id + ".png";
            schedule(file, now, now, 0);
            parts.append({file, length - animated, 1});
        }
        previous = now;
    }
    pool.waitForDone();
    if (failed)
        return {};
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    w.writeStartDocument();
    w.writeStartElement("mlt");
    w.writeAttribute("LC_NUMERIC", "C");
    w.writeEmptyElement("profile");
    w.writeAttribute("width", QString::number(size.width()));
    w.writeAttribute("height", QString::number(size.height()));
    const int den = std::abs(fps * 1001 - qRound(fps * 1001)) < 0.0001 ? 1001 : 1000000;
    const int num = qRound(fps * den);
    const int div = std::gcd(num, den);
    w.writeAttribute("frame_rate_num", QString::number(num / div));
    w.writeAttribute("frame_rate_den", QString::number(den / div));
    w.writeAttribute("sample_aspect_num", "1");
    w.writeAttribute("sample_aspect_den", "1");
    w.writeAttribute("display_aspect_num", QString::number(size.width()));
    w.writeAttribute("display_aspect_den", QString::number(size.height()));
    w.writeAttribute("progressive", "1");
    w.writeAttribute("colorspace", "709");
    auto property = [&](const QString &name, const QString &value) {
        w.writeStartElement("property");
        w.writeAttribute("name", name);
        w.writeCharacters(value);
        w.writeEndElement();
    };
    for (int i = 0; i < parts.size(); ++i) {
        const auto &part = parts.at(i);
        w.writeStartElement("producer");
        w.writeAttribute("id", "p" + QString::number(i));
        w.writeAttribute("out", QString::number(part.length - 1));
        property("mlt_service", "qimage");
        property("resource", part.file);
        property("ttl", QString::number(part.repeat));
        property("length", QString::number(part.length));
        w.writeEndElement();
    }
    w.writeStartElement("playlist");
    for (int i = 0; i < parts.size(); ++i) {
        w.writeEmptyElement("entry");
        w.writeAttribute("producer", "p" + QString::number(i));
        w.writeAttribute("in", "0");
        w.writeAttribute("out", QString::number(parts.at(i).length - 1));
    }
    w.writeEndElement();
    w.writeEndElement();
    w.writeEndDocument();
    const auto path = dir.filePath(QString::fromLatin1(digest(xml)) + ".mlt");
    if (QFileInfo(path).size() != xml.size()) {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(xml) != xml.size() || !file.commit())
            return {};
    }
    return path;
}
} // namespace StatCard
