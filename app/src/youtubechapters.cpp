// SPDX-License-Identifier: GPL-3.0-or-later
#include "youtubechapters.h"

#include <QCoreApplication>
#include <algorithm>
#include <cmath>

namespace YouTubeChapters {

static QString stamp(int seconds, bool hours)
{
    const int h = seconds / 3600, m = (seconds / 60) % 60, s = seconds % 60;
    if (hours)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QStringLiteral("%1:%2").arg(seconds / 60, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}

QString format(QList<Chapter> chapters, double fps, int durationFrames, QStringList *warnings)
{
    if (fps <= 0)
        fps = 30;
    std::stable_sort(chapters.begin(), chapters.end(), [](const Chapter &a, const Chapter &b) {
        return a.frame < b.frame;
    });
    struct Line
    {
        int seconds;
        QString title;
    };
    QList<Line> lines;
    for (const auto &c : chapters) {
        const int seconds = int(std::floor(c.frame / fps));
        const QString title = c.title.simplified();
        if (!lines.isEmpty() && lines.last().seconds == seconds)
            continue;
        lines.append({seconds, title.isEmpty() ? QStringLiteral("Chapter %1").arg(lines.size() + 1) : title});
    }
    if (lines.isEmpty() || lines.first().seconds > 0)
        lines.prepend({0, QStringLiteral("Intro")});
    const int total = int(std::floor(std::max(durationFrames, 0) / fps));
    const bool hours = std::max(total, lines.last().seconds) >= 3600;
    QString text;
    for (const auto &l : lines)
        text += stamp(l.seconds, hours) + QLatin1Char(' ') + l.title + QLatin1Char('\n');
    if (warnings) {
        if (lines.size() < 3)
            warnings->append(QCoreApplication::translate("YouTubeChapters",
                                                         "YouTube needs at least 3 chapters."));
        for (int i = 0; i < lines.size(); ++i) {
            const int end = i + 1 < lines.size() ? lines[i + 1].seconds : total;
            if ((i + 1 < lines.size() || total > 0) && end - lines[i].seconds < 10) {
                warnings->append(QCoreApplication::translate("YouTubeChapters",
                                                             "\"%1\" is shorter than 10 seconds.")
                                     .arg(lines[i].title));
            }
        }
    }
    return text;
}

} // namespace YouTubeChapters
