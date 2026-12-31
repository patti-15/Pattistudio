// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: real pointer interaction and an optional render of the new artwork.
#include "dialogs/regionmaskdialog.h"
#include "statcard.h"
#include "../mltmodule/duelart.h"
#include <QApplication>
#include <QtTest/QTest>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    int seen = -1;
    RegionMaskDialog dialog(9, [&](int n) {
        seen = n;
        QImage frame(640, 360, QImage::Format_RGB32);
        frame.fill(Qt::black);
        return frame;
    }, nullptr);
    dialog.show();
    app.processEvents();
    auto canvas = dialog.canvas;
    auto ok = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    CHECK(!ok->isEnabled() && seen == 0);
    const auto view = canvas->viewportRect();
    auto point = [&](double f) { return (view.topLeft() + QPointF(view.width()*f, view.height()*f)).toPoint(); };
    QTest::mousePress(canvas, Qt::LeftButton, {}, point(.75));
    QTest::mouseRelease(canvas, Qt::LeftButton, {}, point(.25));
    CHECK(ok->isEnabled() && qAbs(canvas->region.width() - .5) < .01);
    dialog.findChild<QSlider *>()->setValue(8);
    CHECK(seen == 8 && qAbs(canvas->region.top() - .25) < .01);
    for (auto combo : dialog.findChildren<QComboBox *>())
        combo->setCurrentIndex(1);
    CHECK(canvas->ellipse && canvas->erase);
    QTest::mousePress(canvas, Qt::LeftButton, {}, point(.5));
    QTest::mouseRelease(canvas, Qt::LeftButton, {}, point(1.2));
    CHECK(ok->isEnabled() && canvas->region.bottomRight() == QPointF(1, 1));
    auto card = StatCard::Card::defaults();
    StatCard::applyTheme(card, "prism");
    card.title = "Seeker";
    card.showValue = true;
    card.valueMax = 10;
    card.labelStyle.align = "left";
    const QSize size(1280, 720);
    auto image = StatCard::renderFrame(card, size, 2.3);
    CHECK(!image.isNull() && card.panelEffect == "prism");
    if (argc > 1) {
        QString dir = QString::fromLocal8Bit(argv[1]);
        CHECK(image.save(dir + "/prism.png"));
        image.fill(QColor("#0d1020"));
        QPainter p(&image);
        DuelArt::results(p, QColor("#56ceff"), QColor("#ff555f"), QColor("#56ceff"), .5);
        // Sample text occupies the same normalized guides as the dynamic MLT layers.
        auto line = [&](int y, int h, int px, QColor color, QString text) {
            QFont font("Segoe UI");
            font.setBold(true);
            font.setPixelSize(px);
            p.setFont(font);
            p.setPen(color);
            p.drawText(QRect(0, y, 1280, h), Qt::AlignCenter, text);
        };
        line(86, 86, 62, Qt::white, "RESULTS");
        line(245, 72, 45, QColor("#56ceff"), "EMPATTI    01:42.10");
        line(331, 72, 45, QColor("#ff555f"), "RIVAL    01:49.55");
        line(432, 58, 30, Qt::white, "Difference   00:07.45");
        line(518, 86, 54, QColor("#56ceff"), "WINNER: EMPATTI");
        p.end();
        CHECK(image.save(dir + "/duel.png"));
    }
    puts("PASS: mask UI, reverse drag, scrub, shape, copy/erase, clipping and Prism render");
}
