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

#ifndef COMPACTDOUBLESPINBOX_H
#define COMPACTDOUBLESPINBOX_H

#include <QDoubleSpinBox>

// A QDoubleSpinBox that keeps its full precision but shows no trailing zeros:
// 1 instead of 1.000000, 1.5 instead of 1.500000 (in the user's locale).
class CompactDoubleSpinBox : public QDoubleSpinBox
{
public:
    explicit CompactDoubleSpinBox(QWidget *parent = nullptr)
        : QDoubleSpinBox(parent)
    {}

protected:
    QString textFromValue(double value) const override
    {
        QString text = locale().toString(value, 'f', decimals());
        const QChar point = locale().decimalPoint().at(0);
        if (text.contains(point)) {
            while (text.endsWith('0'))
                text.chop(1);
            if (text.endsWith(point))
                text.chop(1);
        }
        return text;
    }

    // Accept both 1,5 and 1.5 whatever the locale.
    QValidator::State validate(QString &input, int &pos) const override
    {
        normalize(input);
        return QDoubleSpinBox::validate(input, pos);
    }

    double valueFromText(const QString &text) const override
    {
        QString copy = text;
        normalize(copy);
        return QDoubleSpinBox::valueFromText(copy);
    }

private:
    void normalize(QString &text) const
    {
        const QChar point = locale().decimalPoint().at(0);
        const QChar other = point == QLatin1Char('.') ? QLatin1Char(',') : QLatin1Char('.');
        // Speed-like values never need a thousands separator.
        text.replace(other, point);
    }
};

#endif // COMPACTDOUBLESPINBOX_H
