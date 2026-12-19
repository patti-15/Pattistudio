/*
 * Copyright (c) 2026 Patti'studio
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

#ifndef GAMINGDIALOGWIDGETS_H
#define GAMINGDIALOGWIDGETS_H

// Small widgets shared by the Gaming Toolkit template dialogs.

#include <QColorDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QWidget>

#include <functional>

namespace GamingDialog {

inline QColor buttonColor(QPushButton *b)
{
    return b->property("color").value<QColor>();
}

inline void setButtonColor(QPushButton *b, const QColor &c)
{
    b->setProperty("color", c);
    b->setText(c.name(QColor::HexRgb).toUpper());
    b->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; border: 1px solid #555;"
                                    " border-radius: 4px; padding: 3px 10px; }")
                         .arg(c.name(), c.lightness() > 140 ? "#000" : "#fff"));
}

inline QPushButton *colorButton(QWidget *parent)
{
    auto b = new QPushButton(parent);
    QObject::connect(b, &QPushButton::clicked, b, [b, parent]() {
        const QColor c = QColorDialog::getColor(buttonColor(b), parent);
        if (c.isValid())
            setButtonColor(b, c);
    });
    return b;
}

inline QDoubleSpinBox *percent(double min, double max, double step = 1)
{
    auto s = new QDoubleSpinBox;
    s->setRange(min, max);
    s->setSingleStep(step);
    s->setDecimals(1);
    s->setSuffix(" %");
    return s;
}

inline QWidget *row(std::initializer_list<QWidget *> widgets)
{
    auto w = new QWidget;
    auto l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    for (auto x : widgets)
        l->addWidget(x);
    return w;
}

inline QWidget *fileRow(QLineEdit *edit, QWidget *parent, const QString &filter, std::function<void(const QString &)> picked = {})
{
    auto browse = new QPushButton(QObject::tr("Browse..."));
    auto clear = new QPushButton(QObject::tr("Clear"));
    QObject::connect(browse, &QPushButton::clicked, parent, [=]() {
        const QString start = edit->text().isEmpty() ? QString() : QFileInfo(edit->text()).absolutePath();
        const QString path = QFileDialog::getOpenFileName(parent, QObject::tr("Open File"), start, filter);
        if (!path.isEmpty()) {
            edit->setText(path);
            if (picked)
                picked(path);
        }
    });
    QObject::connect(clear, &QPushButton::clicked, parent, [=]() {
        edit->clear();
        if (picked)
            picked(QString());
    });
    edit->setReadOnly(true);
    return row({edit, browse, clear});
}

inline QString videoFilter()
{
    return QObject::tr("Videos (*.mp4 *.mkv *.mov *.avi *.webm *.m4v *.flv *.ts);;All Files (*)");
}
inline QString imageFilter()
{
    return QObject::tr("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif);;All Files (*)");
}

} // namespace GamingDialog

#endif // GAMINGDIALOGWIDGETS_H
