// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: resolution-independent race plates underneath editable text.
#pragma once
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace DuelArt {
inline QColor tint(QColor c, int alpha)
{
    c.setAlpha(alpha);
    return c;
}

inline void plate(QPainter &p, QRectF r, QColor accent, bool right, double phase)
{
    p.save();
    p.translate(right ? r.right() : r.left(), r.top());
    if (right)
        p.scale(-1, 1);
    const double w = r.width(), h = r.height(), bevel = qMin(h * .33, w * .10);
    QPainterPath path;
    path.lineTo(w, 0);
    path.lineTo(w - bevel, h);
    path.lineTo(0, h);
    path.closeSubpath();
    QLinearGradient g(0, 0, w, h);
    g.setColorAt(0, tint(accent.darker(380), 236));
    g.setColorAt(.6, QColor(9, 12, 25, 218));
    g.setColorAt(1, tint(accent.darker(235), 150));
    p.fillPath(path, g);
    p.setClipPath(path, Qt::IntersectClip);
    for (int i = 0; i < 4; ++i) {
        const double x = w - i * bevel * .55;
        p.setPen(QPen(tint(accent, 150 - 36 * i), bevel * .27));
        p.drawLine(QPointF(x, 0), QPointF(x - bevel, h));
    }
    p.fillRect(QRectF(0, 0, w * .012, h), accent);
    QLinearGradient line(0, 0, w, 0);
    line.setColorAt(0, accent);
    line.setColorAt(.7, tint(accent, 75));
    line.setColorAt(1, tint(accent, 0));
    p.fillRect(QRectF(0, h * .975, w, h * .025), line);
    QRadialGradient glint(w * phase, h, w * .19);
    glint.setColorAt(0, QColor(255, 255, 255, 230));
    glint.setColorAt(.11, tint(accent, 95));
    glint.setColorAt(1, Qt::transparent);
    p.fillRect(QRectF(0, h * .975, w, h * .025), glint);
    p.restore();
}

inline void results(QPainter &p, QColor a, QColor b, QColor winner, double phase)
{
    // Canonical 16:9 layout, scaled with the same normalized guides as the text.
    p.save();
    p.scale(p.device()->width() / 1920., p.device()->height() / 1080.);
    p.setRenderHint(QPainter::Antialiasing);
    for (int side : {-1, 1}) {
        const QColor color = side < 0 ? a : b;
        const QPointF origin(960 + side * 925, 510);
        QRadialGradient halo(origin, 960);
        halo.setColorAt(0, tint(color, 108));
        halo.setColorAt(.67, tint(color, 18));
        halo.setColorAt(1, tint(color, 0));
        p.fillRect(QRectF(0, 0, 1920, 1080), halo);
        p.setPen(QPen(tint(color, 42), 2));
        for (int i = 0; i < 6; ++i) {
            double radius = 330 + 32 * i;
            p.drawArc(QRectF(origin.x() - radius, origin.y() - radius, radius * 2, radius * 2),
                      int(16 * ((side < 0 ? -65 : 115) + 5 * i + phase * 15)), 1440);
        }
        p.setPen(QPen(tint(color, 165), 2));
        p.drawLine(QPointF(960 + side * 22, 300), QPointF(960 + side * 490, 300));
    }
    p.translate(960, 300);
    p.rotate(45);
    p.fillRect(QRectF(-8, -8, 16, 16), winner);
    p.rotate(-45);
    p.translate(-960, -300);
    plate(p, {425, 357, 1070, 117}, a, false, phase);
    plate(p, {425, 487, 1070, 117}, b, true, phase);
    QLinearGradient band(210, 0, 1710, 0);
    band.setColorAt(0, tint(winner, 0));
    band.setColorAt(.5, tint(winner, 64));
    band.setColorAt(1, tint(winner, 0));
    p.fillRect(QRectF(210, 758, 1500, 172), band);
    p.fillRect(QRectF(210, 758, 1500, 3), band);
    p.fillRect(QRectF(210, 927, 1500, 3), band);
    p.restore();
}
// Patti'studio: share the vector paths between Look samples and the exported frames.
inline void ornament(QPainter &p, QPointF center, double radius, QColor color)
{
    p.save();
    p.translate(center);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    for (int i = 0; i < 4; ++i) {
        QPainterPath petal;
        petal.moveTo(0, -radius);
        petal.quadTo(0, 0, radius, 0);
        petal.lineTo(0, 0);
        p.drawPath(petal);
        p.rotate(90);
    }
    p.restore();
}

inline void ribbon(QPainter &p, QRectF box, QColor color, bool right, double phase, const QString &look)
{
    if (look == "classic")
        return;
    if (look != "clean" && look != "cinema" && look != "pop") {
        plate(p, box, color, right, phase);
        return;
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(right ? box.right() : box.left(), box.top());
    if (right)
        p.scale(-1, 1);
    const double w = box.width(), h = box.height();
    const QRectF r(0, 0, w, h);
    p.setPen(Qt::NoPen);
    if (look == "clean") {
        QLinearGradient fade(0, 0, w, 0);
        fade.setColorAt(0, QColor(9, 14, 21, 218));
        fade.setColorAt(.72, QColor(9, 14, 21, 160));
        fade.setColorAt(1, QColor(9, 14, 21, 0));
        p.fillRect(r, fade);
        p.setBrush(color);
        p.drawRoundedRect(QRectF(0, h * .14, h * .045, h * .72), h * .022, h * .022);
    } else if (look == "cinema") {
        QLinearGradient gold(0, 0, w, 0);
        gold.setColorAt(0, QColor("#815327"));
        gold.setColorAt(.2 + .6 * phase, QColor("#fff0bd"));
        gold.setColorAt(1, QColor("#a57941"));
        p.fillRect(r, QColor(17, 12, 11, 220));
        const double line = qMax(.8, h * .014);
        p.fillRect(QRectF(0, 0, w, line), gold);
        p.fillRect(QRectF(0, h - line, w, line), gold);
        p.setBrush(gold);
        p.translate(w, h / 2);
        p.rotate(45);
        p.drawRect(QRectF(-.075 * h, -.075 * h, .15 * h, .15 * h));
    } else {
        const double radius = h * .22;
        p.setBrush(color);
        p.drawRoundedRect(r.translated(h * .04, h * .055), radius, radius);
        p.setBrush(QColor("#211333"));
        p.setPen(QPen(QColor("#fff8ed"), h * .024));
        p.drawRoundedRect(r, radius, radius);
        ornament(p, {w - .09 * h, .12 * h}, h * (.12 + .055 * phase), QColor("#ffdc54"));
    }
    p.restore();
}

inline void screen(QPainter &p, QColor a, QColor b, QColor win, double phase, const QString &look)
{
    if (look == "classic")
        return;
    if (look != "clean" && look != "cinema" && look != "pop") {
        results(p, a, b, win, phase);
        return;
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(p.device()->width() / 1920., p.device()->height() / 1080.);
    if (look == "clean") {
        p.setPen(QPen(QColor(255, 255, 255, 48), 2));
        for (int y : {315, 480, 640})
            p.drawLine(410, y, 1510, y);
        p.fillRect(QRectF(407, 365, 9, 101), a);
        p.fillRect(QRectF(407, 495, 9, 101), b);
        p.fillRect(QRectF(874, 946, 172, 6), win);
    } else if (look == "cinema") {
        const QColor gold("#ecbf7c");
        QRadialGradient light(960, 1060, 1200);
        light.setColorAt(0, QColor(157, 83, 22, 115));
        light.setColorAt(1, QColor(62, 38, 11, 0));
        p.fillRect(QRectF(0, 0, 1920, 1080), light);
        p.setPen(QPen(tint(gold, 135), 2));
        p.drawRect(QRectF(46, 46, 1828, 988));
        p.drawRect(QRectF(55, 55, 1810, 970));
        for (int y : {296, 760, 946}) {
            p.drawLine(510, y, 935, y);
            p.drawLine(985, y, 1410, y);
            ornament(p, {960., double(y)}, 16 + 4 * phase, gold);
        }
        for (int side : {-1, 1}) {
            p.setPen(QPen(tint(gold, 60), 1.7));
            for (int i = 0; i < 3; ++i)
                p.drawEllipse(QPointF(960 + side * 976, 540), 341 + 18 * i, 341 + 18 * i);
        }
    } else {
        for (int side : {-1, 1}) {
            p.save();
            p.translate(960 + side * 970, 540);
            p.rotate(side * 14);
            p.fillRect(QRectF(-290, -700, 580, 1400), tint(side < 0 ? a : b, 90));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 39));
            for (int i = -6; i <= 6; ++i)
                for (int j = -10; j <= 10; ++j)
                    p.drawEllipse(QPointF(i * 44, j * 54), 5., 5.);
            p.restore();
        }
        ribbon(p, {430, 351, 1060, 112}, a, false, phase, look);
        ribbon(p, {430, 487, 1060, 112}, b, true, phase, look);
        ornament(p, {530, 182}, 42 + 14 * phase, QColor("#ffdf53"));
        ornament(p, {1390, 200}, 30 + 10 * phase, QColor("#ffdf53"));
        p.setPen(QPen(win, 9, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(700, 944, 1220, 944);
    }
    p.restore();
}
} // namespace DuelArt
