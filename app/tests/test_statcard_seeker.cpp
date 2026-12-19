// SPDX-License-Identifier: GPL-3.0-or-later
// Checks the Before/After tools of the stat card: the change view, the hidden
// values of a poll card, segmented bars, the light pass and the Seeker theme.
#include "statcard.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QtTest>
#include <iostream>

using namespace StatCard;

static Card card(bool change, bool hidden, int from, int value)
{
    Card c = Card::defaultsFor("stats");
    applyTheme(c, "seeker");
    c.showValue = true;
    c.valueMax = 10;
    c.showChange = change;
    c.hiddenValues = hidden;
    c.rows.clear();
    Row row;
    row.label = "Arena";
    row.from = from;
    row.value = value;
    row.verdict = verdictForChange(from, value);
    c.rows << row;
    return c;
}

// Pixels of a hue, however light or dark the gloss makes them.
static int count(const QImage &image, bool green)
{
    int n = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int r = qRed(line[x]), g = qGreen(line[x]), b = qBlue(line[x]);
            if (qAlpha(line[x]) < 200)
                continue;
            if (green ? (g > 110 && r < g * 0.6 && b < g * 0.5)
                      : (r > 110 && g < r * 0.45 && b < r * 0.5))
                ++n;
        }
    }
    return n;
}

// Pixels near a color, within a tolerance per channel.
static int count(const QImage &image, const QColor &color, int tolerance)
{
    int n = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb px = line[x];
            if (qAbs(qRed(px) - color.red()) <= tolerance
                && qAbs(qGreen(px) - color.green()) <= tolerance
                && qAbs(qBlue(px) - color.blue()) <= tolerance && qAlpha(px) > 200)
                ++n;
        }
    }
    return n;
}

static int fail(const char *what)
{
    std::cout << "FAIL " << what << "\n";
    return 1;
}

static int run()
{
    const QSize size(1920, 1080);
    const double end = 6.0;
    auto frame = [&](const Card &c, double t = 6.0) {
        return renderFrame(c, size, t).convertToFormat(QImage::Format_ARGB32);
    };

    // The theme.
    Card seeker = Card::defaults();
    applyTheme(seeker, "seeker");
    if (seeker.barEffect != "segments" || seeker.panelEffect != "metal"
        || seeker.upColor != QColor("#39ff14") || seeker.downColor != QColor("#ff1838")
        || seeker.accentColor != QColor("#a855f7"))
        return fail("seeker theme");
    applyTheme(seeker, "gray");
    if (seeker.accentColor.isValid())
        return fail("the accent stays after another theme");
    std::cout << "PASS seeker theme\n";

    // The new settings survive a save.
    Card saved = card(true, true, 30, 70);
    saved.panelShine = true;
    const Card loaded = Card::fromJson(
        QJsonDocument::fromJson(QJsonDocument(saved.toJson()).toJson()).object());
    if (!loaded.showChange || !loaded.hiddenValues || !loaded.panelShine
        || loaded.accentColor != saved.accentColor)
        return fail("json");
    std::cout << "PASS saved and loaded\n";

    // A gain shows the up color, a loss the down color; neither without the change view.
    const bool up = true, down = false;
    const QImage gain = frame(card(true, false, 50, 80));
    const QImage loss = frame(card(true, false, 80, 50));
    const QImage plainGain = frame(card(false, false, 50, 80));
    // Small amounts of the up color are in the badge; the gain cells are far more.
    if (count(gain, up) < count(plainGain, up) + 2000)
        return fail("a gain fills in the up color");
    if (count(loss, up) > 50)
        return fail("a loss shows no green");
    std::cout << "PASS gain green " << count(gain, up) << " px\n";

    // A loss turns red and leaves a red ghost while the bar retracts, then fades.
    const QImage retracting = frame(card(true, false, 80, 50), 0.75);
    const QImage plainLoss = frame(card(false, false, 80, 50), 0.75);
    if (count(retracting, down) < count(plainLoss, down) + 1500)
        return fail("a loss shows red while it retracts");
    if (count(retracting, down) <= count(loss, down))
        return fail("the loss fades once the bar settles");
    std::cout << "PASS the loss fades after the bar settles\n";

    // Hidden values: the same picture whatever the values.
    if (frame(card(false, true, 0, 20)) != frame(card(false, true, 0, 90))
        || frame(card(true, true, 10, 20)) != frame(card(false, true, 0, 90)))
        return fail("hidden values give nothing away");
    std::cout << "PASS hidden values give nothing away\n";

    // Segments: a fuller bar lights more of the violet cells, proportionally.
    const QColor violet("#a855f7");
    const int quarter = count(frame(card(false, false, 0, 25)), violet, 60);
    const int threeQuarters = count(frame(card(false, false, 0, 75)), violet, 60);
    if (quarter < 500 || threeQuarters < quarter * 2.0 || threeQuarters > quarter * 3.6)
        return fail("segments fill in proportion");
    std::cout << "PASS segments " << quarter << " / " << threeQuarters << " px\n";

    // The light pass runs once, then the card is still again.
    Card shine = card(false, false, 0, 70);
    shine.panelShine = true;
    const double length = animationSeconds(shine);
    Card still = shine;
    still.panelShine = false;
    if (length <= animationSeconds(still))
        return fail("the light pass is part of the entrance");
    bool passed = false;
    for (double t = animationSeconds(still) - 0.5; t < length; t += 0.1)
        passed = passed || frame(shine, t) != frame(still, t);
    if (!passed || frame(shine, end) != frame(still, end))
        return fail("one light pass");
    std::cout << "PASS one light pass\n";
    return 0;
}

class TestStatCardSeeker : public QObject
{
    Q_OBJECT
private slots:
    void beforeAndAfter() { QCOMPARE(run(), 0); }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TestStatCardSeeker test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_statcard_seeker.moc"
