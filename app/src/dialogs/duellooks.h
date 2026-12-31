// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: use the same artwork for the picker and the MLT card filter.
#pragma once
#include "../../mltmodule/duelart.h"
#include <QImage>
#include <QCoreApplication>

namespace DuelLooks {
struct Preset
{
    QString id, title, font;
    QColor a, b, background, divider;
    int name, detail, timer, line;
};

inline QList<Preset> presets()
{
    auto tr = [](const char *s) { return QCoreApplication::translate("HeadToHeadDialog", s); };
    return {
        {"arena", tr("Arena Pro"), "Bahnschrift", "#49d6ff", "#ff586e", "#0c1121", "#f2f6ff", 66, 38, 82, 5},
        {"clean", tr("Studio Clean"), "Segoe UI", "#edf5ff", "#85e4cf", "#11171b", "#ecf3f1", 54, 32, 66, 2},
        {"cinema", tr("Cinema Gold"), "Georgia", "#f6d49c", "#ffeddb", "#140f0d", "#eac68b", 61, 34, 68, 3},
        {"pop", tr("Creator Pop"), "Arial Black", "#5af4ef", "#ff89d5", "#231239", "#ffdb54", 61, 32, 74, 8},
        {"classic", tr("Classic"), "Segoe UI", "#5edaff", "#ff6572", "#101014", "#e01f3d", 64, 40, 84, 6}
    };
}

inline QImage sample(const Preset &s)
{
    QImage image(768, 432, QImage::Format_ARGB32_Premultiplied);
    image.fill(s.background);
    QPainter p(&image);
    DuelArt::screen(p, s.a, s.b, s.a, .52, s.id);
    auto line = [&](int y, int height, int size, QColor color, const QString &text) {
        QFont font(s.font);
        font.setPixelSize(size);
        font.setBold(true);
        p.setFont(font);
        p.setPen(color);
        p.drawText(QRect(0, y, 768, height), Qt::AlignCenter, text);
    };
    line(52, 52, 38, s.divider, "RESULTS");
    line(147, 43, 27, s.a, "EMPATTI    01:42.10");
    line(199, 43, 27, s.b, "RIVAL    01:49.55");
    line(259, 35, 20, Qt::white, "Difference   00:07.45");
    line(311, 52, 34, s.a, "WINNER: EMPATTI");
    p.end();
    return image;
}
} // namespace DuelLooks
