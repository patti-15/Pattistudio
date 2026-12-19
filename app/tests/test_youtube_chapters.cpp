// SPDX-License-Identifier: GPL-3.0-or-later
#include "youtubechapters.h"

#include <QtTest/QtTest>

using YouTubeChapters::Chapter;

class TestYouTubeChapters : public QObject
{
    Q_OBJECT

private slots:
    void rangerSample()
    {
        // The Empatti brief's Ranger chapters, markers given out of order.
        const double fps = 60;
        QList<Chapter> markers{{int(140 * fps), "1v1 (Blade Dancer)"},
                               {0, "Ratings"},
                               {int(514 * fps), "PvE (Mermen Dungeon)"},
                               {int(31 * fps), "1v1 (Mage)"},
                               {int(255 * fps), "Catacombs (Group Fights)"},
                               {int(143 * fps) + 30, "Arena"}}; // 02:23.5 -> 02:23
        QStringList warnings;
        const QString text = YouTubeChapters::format(markers, fps, int(600 * fps), &warnings);
        QCOMPARE(text,
                 QStringLiteral("00:00 Ratings\n"
                                "00:31 1v1 (Mage)\n"
                                "02:20 1v1 (Blade Dancer)\n"
                                "02:23 Arena\n"
                                "04:15 Catacombs (Group Fights)\n"
                                "08:34 PvE (Mermen Dungeon)\n"));
        // 02:20 -> 02:23 is only 3 seconds.
        QCOMPARE(warnings.size(), 1);
    }

    void exactBriefTimes()
    {
        QList<Chapter> markers{{0, "Ratings"},
                               {31 * 30, "1v1 (Mage)"},
                               {100 * 30, "1v1 (Blade Dancer)"},
                               {143 * 30, "Arena"},
                               {255 * 30, "Catacombs (Group Fights)"},
                               {514 * 30, "PvE (Mermen Dungeon)"}};
        QStringList warnings;
        QCOMPARE(YouTubeChapters::format(markers, 30, 600 * 30, &warnings),
                 QStringLiteral("00:00 Ratings\n00:31 1v1 (Mage)\n01:40 1v1 (Blade Dancer)\n"
                                "02:23 Arena\n04:15 Catacombs (Group Fights)\n"
                                "08:34 PvE (Mermen Dungeon)\n"));
        QVERIFY(warnings.isEmpty());
    }

    void introAndHours()
    {
        QStringList warnings;
        const QString text = YouTubeChapters::format({{30 * 90, "  Fight\t one "}, {30 * 3700, ""}},
                                                     30,
                                                     30 * 4000,
                                                     &warnings);
        QCOMPARE(text,
                 QStringLiteral("0:00:00 Intro\n0:01:30 Fight one\n1:01:40 Chapter 2\n"));
        QVERIFY(warnings.isEmpty());
        QStringList few;
        YouTubeChapters::format({}, 30, 300, &few);
        QVERIFY(!few.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestYouTubeChapters)
#include "test_youtube_chapters.moc"
