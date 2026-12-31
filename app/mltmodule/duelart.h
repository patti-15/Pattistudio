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
} // namespace DuelArt
