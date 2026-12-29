// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: one active 24-step transition, not a buffer per card.
#pragma once
#include <QPixmap>
#include <QString>
#include <array>

class TransitionPreview
{
public:
    template<typename Draw>
    QPixmap advance(const QString &style, qreal ratio, int tick, Draw draw)
    {
        if (style != m_style || ratio != m_ratio) {
            reset();
            m_style = style;
            m_ratio = ratio;
        }
        const int index = qBound(0, tick % 36 - 6, 24);
        if (index == m_previous)
            return {}; // already showing the held frame
        m_previous = index;
        auto &frame = m_frames[index];
        if (frame.isNull()) {
            auto rendered = draw(index / 24.0);
            // Skip caching unusually large cards (4 MiB limit for the loop).
            if (qint64(rendered.width()) * rendered.height() * 4 * 25 > 4 * 1024 * 1024)
                return rendered;
            frame = rendered;
        }
        return frame;
    }

    void reset()
    {
        if (m_previous >= 0)
            m_frames.fill(QPixmap());
        m_previous = -1;
    }

private:
    std::array<QPixmap, 25> m_frames;
    QString m_style;
    qreal m_ratio = 0;
    int m_previous = -1;
};
