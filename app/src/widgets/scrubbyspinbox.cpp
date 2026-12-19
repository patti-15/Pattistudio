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

#include "scrubbyspinbox.h"

#include <QAbstractSpinBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QSpinBox>

static const int kDragThreshold = 3;   // pixels before a press becomes a drag
static const int kEmitIntervalMs = 60; // live update rate while dragging

void ScrubbySpinBox::install(QAbstractSpinBox *box)
{
    if (!box || box->property("pattistudio:scrubby").toBool())
        return;
    box->setProperty("pattistudio:scrubby", true);
    new ScrubbySpinBox(box);
}

ScrubbySpinBox::ScrubbySpinBox(QAbstractSpinBox *box)
    : QObject(box)
    , m_box(box)
{
    if (auto edit = box->findChild<QLineEdit *>()) {
        edit->installEventFilter(this);
        edit->setCursor(Qt::SizeHorCursor);
    }
    box->setToolTip(box->toolTip().isEmpty()
                        ? tr("Drag left or right to change, click to type")
                        : box->toolTip());
}

bool ScrubbySpinBox::eventFilter(QObject *watched, QEvent *event)
{
    auto edit = qobject_cast<QLineEdit *>(watched);
    if (!edit)
        return false;
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto me = static_cast<QMouseEvent *>(event);
        // While typing in the box, the mouse selects text as usual. (Qt gives
        // the box focus before this press arrives, so focus can't tell.)
        if (me->button() != Qt::LeftButton || m_editing)
            return false;
        m_pressed = true;
        m_scrubbing = false;
        m_remainder = 0.0;
        m_pressPos = m_lastPos = me->globalPosition().toPoint();
        return true;
    }
    case QEvent::MouseMove: {
        if (!m_pressed)
            return false;
        auto me = static_cast<QMouseEvent *>(event);
        const QPoint pos = me->globalPosition().toPoint();
        if (!m_scrubbing) {
            if (qAbs(pos.x() - m_pressPos.x()) < kDragThreshold)
                return true;
            m_scrubbing = true;
            m_lastEmit.start();
        }
        double factor = 1.0;
        if (me->modifiers() & Qt::ShiftModifier)
            factor = 10.0;
        else if (me->modifiers() & Qt::ControlModifier)
            factor = 0.1;
        const double delta = (pos.x() - m_lastPos.x()) * factor + m_remainder;
        m_lastPos = pos;
        if (auto dbl = qobject_cast<QDoubleSpinBox *>(m_box)) {
            dbl->setValue(dbl->value() + delta * dbl->singleStep());
            m_remainder = 0.0;
        } else if (auto spin = qobject_cast<QSpinBox *>(m_box)) {
            const int steps = int(delta);
            m_remainder = delta - steps;
            spin->setValue(spin->value() + steps * spin->singleStep());
        }
        if (m_lastEmit.elapsed() >= kEmitIntervalMs) {
            m_lastEmit.restart();
            emit m_box->editingFinished();
        }
        return true;
    }
    case QEvent::MouseButtonRelease: {
        if (!m_pressed)
            return false;
        m_pressed = false;
        if (m_scrubbing) {
            m_scrubbing = false;
            emit m_box->editingFinished();
        } else {
            // A plain click: type a new number.
            m_editing = true;
            edit->setFocus(Qt::MouseFocusReason);
            edit->selectAll();
        }
        return true;
    }
    case QEvent::FocusOut:
        m_editing = false;
        return false;
    default:
        return false;
    }
}
