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

#ifndef ADJUSTSECTION_H
#define ADJUSTSECTION_H

#include <MltProducer.h>
#include <QList>
#include <QWidget>

#include <functional>

class QDoubleSpinBox;
class QLabel;
class QToolButton;

// Patti'studio: folding "Color" and "Audio" blocks under Transform in the
// Properties panel (owner reference 2026-12-09). Each value edits one of the
// clip's standard filters (Brightness, Contrast, Saturation, Gain / Volume);
// the filter is added on the first edit, every change is one undo step and
// Effect Controls shows the same values.
class AdjustSection : public QWidget
{
    Q_OBJECT
public:
    enum Kind { Color, Audio };
    AdjustSection(Kind kind, Mlt::Producer &producer, QWidget *parent = nullptr);

public slots:
    void reload();

private:
    struct Row
    {
        QString label;
        QString filterId;
        QStringList properties; // the first one is read; animated if it has '='
        double defaultValue;
        std::function<double(Mlt::Filter &)> read;
        std::function<void(QObject *filter, double)> write;
        QDoubleSpinBox *box{nullptr};
    };
    void addRow(const QString &label,
                const QString &filterId,
                const QStringList &properties,
                double min,
                double max,
                double defaultValue,
                const QString &suffix,
                std::function<double(Mlt::Filter &)> read,
                std::function<void(QObject *filter, double)> write);
    void apply(int index);
    void editVolume(bool toggle);
    QToolButton *m_previous{nullptr}, *m_key{nullptr}, *m_next{nullptr};
    Mlt::Filter *findFilter(const QString &id) const;

    Kind m_kind;
    Mlt::Producer m_producer;
    QToolButton *m_toggle;
    QWidget *m_body;
    QList<Row> m_rows;
    QLabel *m_note;
    bool m_loading{false};
};

#endif // ADJUSTSECTION_H
