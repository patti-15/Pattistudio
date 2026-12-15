// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio (Empatti brief, chapters): YouTube chapter text from markers.
#ifndef YOUTUBECHAPTERS_H
#define YOUTUBECHAPTERS_H

#include <QList>
#include <QString>
#include <QStringList>

namespace YouTubeChapters {

struct Chapter
{
    int frame{0};
    QString title;
};

// "MM:SS Title" lines sorted by time (H:MM:SS once the video is an hour or
// longer). YouTube needs the first chapter at 00:00, so "00:00 Intro" is added
// when no marker is in the first second. Markers in the same second keep the
// first one. `warnings` gets the reasons YouTube would ignore the list (fewer
// than three chapters, or a chapter shorter than ten seconds).
QString format(QList<Chapter> chapters, double fps, int durationFrames, QStringList *warnings = nullptr);

} // namespace YouTubeChapters

#endif
