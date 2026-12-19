// SPDX-License-Identifier: GPL-3.0-or-later
// Link statcard.cpp and scoreboard.cpp with Qt Core and Gui. Pass a test directory.
#include "statcard.h"
#include <QDir>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QPainter>
#include <iostream>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc != 2)
        return 1;
    QDir out(app.arguments().at(1));
    if (!out.mkpath("."))
        return 2;
    auto board = StatCard::Card::defaultsFor("scoreboard");
    const QSize size(960, 540);
    const QImage initial = StatCard::renderFrame(board, size, 59.99);
    board.setScore(90000000, {1, 1});
    board.setScore(60000000, {2, 0});
    board.setScore(60000000, {1, 0});
    board.setScore(90500000, {1, 2});
    board.setScore(90550000, {1, 3});
    board = StatCard::Card::fromJson(board.toJson());
    if (board.scores.size() != 4 || board.scoreAt(59999999) != StatCard::Score(0, 0)
        || board.scoreAt(60000000) != StatCard::Score(1, 0)
        || board.scoreAt(89999999) != StatCard::Score(1, 0)
        || board.scoreAt(90000000) != StatCard::Score(1, 1)
        || board.scoreAt(900000000) != StatCard::Score(1, 3)
        || StatCard::styleJson(board).contains("scores")
        || StatCard::renderFrame(board, size, 59.99) != initial)
        return 3;
    for (const auto &mode : {"pop", "roll", "fade", "cut"}) {
        board.scoreMotion = mode;
        if (StatCard::renderFrame(board, size, 60.13) == initial
            || StatCard::renderFrame(board, size, 61) != StatCard::renderFrame(board, size, 89))
            return 4;
    }
    // Featured themes must preserve the score history and the idle frame.
    for (const auto &theme : {"aurora", "ember"}) {
        auto themed = board;
        StatCard::applyTheme(themed, theme);
        themed = StatCard::Card::fromJson(themed.toJson());
        if (themed.panelEffect != "arena" || themed.scores != board.scores
            || StatCard::renderFrame(themed, size, 0) != StatCard::renderFrame(themed, size, 59.99)
            || StatCard::renderFrame(themed, size, 60.14) == StatCard::renderFrame(themed, size, 61))
            return 8;
        const QSize canvas(1920, 1080);
        const auto area = StatCard::panelRect(themed, canvas).toRect();
        if (!StatCard::renderFrame(themed, canvas, 61).copy(area).save(
                out.filePath(QString::fromLatin1(theme) + ".png")))
            return 9;
    }
    board.scoreMotion = "pop";
    for (int rate : {30, 60}) {
        const auto path = StatCard::scoreboardResource(board, size, rate, out.absolutePath());
        if (path.isEmpty() || path != StatCard::scoreboardResource(board, size, rate, out.absolutePath()))
            return 5;
        std::cout << rate << " " << path.toStdString() << "\n";
    }
    for (double t : {0., 60., 60.13, 61., 90.55, 120.}) {
        if (!StatCard::renderFrame(board, size, t).save(out.filePath(QString::number(t) + ".png")))
            return 6;
    }
    QImage sample(900, 394, QImage::Format_RGB32);
    sample.fill(QColor("#222730"));
    QPainter p(&sample);
    if (board.insetX != 0 || board.insetY != 0)
        return 7;
    for (int i = 0; i < 3; ++i) {
        auto frame = StatCard::renderFrame(board, QSize(1920, 1080), i == 0 ? 0 : i == 1 ? 61 : 90.14);
        const auto rect = StatCard::panelRect(board, frame.size()).toRect();
        p.drawImage(QPoint(408, 20 + i * 123), frame, rect);
        p.setPen(Qt::white);
        p.setFont(QFont("Segoe UI", 18, QFont::DemiBold));
        p.drawText(46, 80 + i * 123, QStringList{"00:00", "01:01", "01:30.14"}.at(i));
    }
    p.end();
    return sample.save(out.filePath("scoreboard.png")) ? 0 : 7;
}
