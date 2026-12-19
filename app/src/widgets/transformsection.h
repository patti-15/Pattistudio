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

#ifndef TRANSFORMSECTION_H
#define TRANSFORMSECTION_H

#include <MltProducer.h>
#include <QWidget>

class QDoubleSpinBox;
class QLabel;
class QSlider;
class QToolButton;
class TimeSpinBox;

// Patti'studio: Premiere-style Transform / Opacity block at the top of the
// Properties panel for a timeline clip. It edits the clip's "Size, Position &
// Rotate" filter (added on first edit) through the filter controller, so every
// change is one undo step and Effect Controls shows the same values.
class TransformSection : public QWidget
{
    Q_OBJECT
public:
    explicit TransformSection(Mlt::Producer &producer, QWidget *parent = nullptr);

public slots:
    void reload();

private:
    enum Channel { Position, Scale, Rotation, Opacity };
    enum Action { Edit, ToggleKey, Freeze, ChangeCurve, MoveKey };
    struct Row {
        QToolButton *clock, *previous, *diamond, *next;
        int before{-1}, after{-1};
        int curve{-1};
        bool animated{false}, keyed{false};
    };
    void apply(Channel channel, Action action = Edit, int argument = -1);
    void moveKey(Channel channel);
    void seek(int frame);
    int clipFrame();
    int clipIn();
    Row m_rows[4];
    TimeSpinBox *m_time;
    Mlt::Filter *findFilter() const;

    Mlt::Producer m_producer;
    QDoubleSpinBox *m_x;
    QDoubleSpinBox *m_y;
    QDoubleSpinBox *m_scale;
    QDoubleSpinBox *m_rotation;
    QSlider *m_opacity;
    QLabel *m_opacityLabel;
    QLabel *m_note;
    bool m_loading{false};
    bool m_animated{false};
    bool m_inside{false};
    int m_first{0}, m_last{0};
};

#endif // TRANSFORMSECTION_H
