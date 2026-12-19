// SPDX-License-Identifier: GPL-3.0-or-later
#include "presetlinks.h"

#include <MltFilter.h>
#include <MltProducer.h>
#include <QFile>
#include <QXmlStreamReader>
#include <QtTest/QtTest>

#include <memory>

// The Rating Bars preset as the app pastes it: its filters, attached in order.
static void attachPreset(Mlt::Producer &producer, const QString &path)
{
    QFile file(path);
    QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(path));
    QXmlStreamReader xml(&file);
    std::unique_ptr<Mlt::Filter> filter;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("filter")) {
            filter.reset(new Mlt::Filter(mlt_filter_new()));
        } else if (xml.isEndElement() && xml.name() == QLatin1String("filter") && filter) {
            producer.attach(*filter);
            filter.reset();
        } else if (xml.isStartElement() && xml.name() == QLatin1String("property") && filter) {
            const QByteArray name = xml.attributes().value("name").toUtf8();
            filter->set(name.constData(), xml.readElementText().toUtf8().constData());
        }
    }
    QVERIFY(!xml.hasError());
}

static QList<int> roleIndexes(Mlt::Producer &producer, const char *role, bool plates)
{
    QList<int> result;
    for (int i = 0; i < producer.filter_count(); ++i) {
        std::unique_ptr<Mlt::Filter> f(producer.filter(i));
        if (!qstrcmp(f->get("pattistudio:rating"), role) && bool(f->get_int("pattistudio:plate")) == plates)
            result << i;
    }
    return result;
}

class TestPresetLinks : public QObject
{
    Q_OBJECT

private slots:
    void scores()
    {
        QCOMPARE(PresetLinks::filledBars("8/10", 10), 8);
        QCOMPARE(PresetLinks::filledBars(" 3 / 10 ", 10), 3);
        QCOMPARE(PresetLinks::filledBars("4/5", 10), 8);
        QCOMPARE(PresetLinks::filledBars("8.5/10", 10), 9);
        QCOMPARE(PresetLinks::filledBars("7,5/10", 10), 8);
        QCOMPARE(PresetLinks::filledBars("12/10", 10), 10);
        QCOMPARE(PresetLinks::filledBars("0/10", 10), 0);
        QCOMPARE(PresetLinks::filledBars("S tier", 10), -1);
        QCOMPARE(PresetLinks::filledBars("5/0", 10), -1);
        QCOMPARE(PresetLinks::filledBars("5/10", 0), -1);
    }

    void ratingBarsFollowTheScore()
    {
        Mlt::Producer producer(mlt_producer_new(nullptr));
        attachPreset(producer, QStringLiteral(PATTI_FILTER_SETS "/Patti'studio Rating Bars"));
        const auto bars = roleIndexes(producer, "slot", false);
        const auto scores = roleIndexes(producer, "score", false);
        QCOMPARE(bars.size(), 10);
        QCOMPARE(scores.size(), 1);
        std::unique_ptr<Mlt::Filter> score(producer.filter(scores.first()));

        // As shipped: nothing to change.
        QVERIFY(!PresetLinks::sync(producer));

        for (const auto &[text, lit] : {std::pair{"3/10", 3}, {"10/10", 10}, {"4/5", 8}, {"0/10", 0}}) {
            score->set("argument", text);
            QVERIFY(PresetLinks::sync(producer));
            for (int k = 0; k < bars.size(); ++k) {
                std::unique_ptr<Mlt::Filter> bar(producer.filter(bars[k]));
                QCOMPARE(QByteArray(bar->get("fgcolour")),
                         QByteArray(k < lit ? "#ff24ed93" : "#ff3a3f47"));
            }
            // The score's drop shadow shows the new score, not the old one.
            std::unique_ptr<Mlt::Filter> shadow(producer.filter(scores.first() - 1));
            QVERIFY(shadow->get_int("pattistudio:plate"));
            QCOMPARE(QByteArray(shadow->get("argument")), QByteArray(text));
        }

        // Text that is not a score leaves the bars as they are.
        score->set("argument", "MAX");
        PresetLinks::sync(producer);
        std::unique_ptr<Mlt::Filter> first(producer.filter(bars.first()));
        QCOMPARE(QByteArray(first->get("fgcolour")), QByteArray("#ff3a3f47"));
    }

    void platesFollowAnyTitle()
    {
        Mlt::Producer producer(mlt_producer_new(nullptr));
        attachPreset(producer, QStringLiteral(PATTI_FILTER_SETS "/Patti'studio Trailer Title"));
        int title = -1;
        for (int i = 0; i < producer.filter_count() && title < 0; ++i) {
            std::unique_ptr<Mlt::Filter> f(producer.filter(i));
            if (!qstrcmp(f->get("mlt_service"), "dynamictext") && !f->get_int("pattistudio:plate"))
                title = i;
        }
        QVERIFY(title > 0);
        std::unique_ptr<Mlt::Filter> text(producer.filter(title));
        text->set("argument", "HOW GOOD IS IT?");
        QVERIFY(PresetLinks::sync(producer));
        std::unique_ptr<Mlt::Filter> shadow(producer.filter(title - 1));
        QCOMPARE(QByteArray(shadow->get("argument")), QByteArray("HOW GOOD IS IT?"));
        // The subtitle (a different text) keeps its own words, and so does
        // its drop shadow.
        int subtitles = 0, subtitleShadows = 0;
        for (int i = title + 1; i < producer.filter_count(); ++i) {
            std::unique_ptr<Mlt::Filter> f(producer.filter(i));
            if (qstrcmp(f->get("argument"), "COMING SOON"))
                continue;
            if (f->get_int("pattistudio:plate"))
                ++subtitleShadows;
            else
                ++subtitles;
        }
        QCOMPARE(subtitles, 1);
        QCOMPARE(subtitleShadows, 1);
    }
};

QTEST_GUILESS_MAIN(TestPresetLinks)
#include "test_preset_links.moc"
