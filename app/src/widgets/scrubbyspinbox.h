/*
 * Copyright (c) 2026 Patti'studio contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef SCRUBBYSPINBOX_H
#define SCRUBBYSPINBOX_H

#include <QElapsedTimer>
#include <QObject>
#include <QPoint>

class QAbstractSpinBox;

// Premiere-style "scrubby" numbers: press on a number and drag right to raise
// it, left to lower it (Shift = 10x faster, Ctrl = 10x finer). A click without
// a drag edits the number as text, as before. While dragging, the box's
// editingFinished() signal is emitted a few times a second so the picture
// follows, and once more on release.
class ScrubbySpinBox : public QObject
{
    Q_OBJECT
public:
    static void install(QAbstractSpinBox *box);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit ScrubbySpinBox(QAbstractSpinBox *box);

    QAbstractSpinBox *m_box;
    QPoint m_pressPos;
    QPoint m_lastPos;
    bool m_pressed{false};
    bool m_scrubbing{false};
    bool m_editing{false}; // typing after a plain click
    double m_remainder{0.0};
    QElapsedTimer m_lastEmit;
};

#endif // SCRUBBYSPINBOX_H
