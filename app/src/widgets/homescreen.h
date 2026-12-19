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

#ifndef HOMESCREEN_H
#define HOMESCREEN_H

#include <QWidget>

class QComboBox;
class QLineEdit;
class QListWidget;
class QLabel;

// Patti'studio (UI-006): Home / Project Launcher after the owner's reference
// (design/reference-home-2026-12-09.png). Covers the main window at start:
// New Project (with 16:9, 9:16, 1:1 shortcuts), Open Project and the recent
// projects with thumbnail, path, last change, duration and size. No intro
// animation.
class HomeScreen : public QWidget
{
    Q_OBJECT
public:
    explicit HomeScreen(QWidget *parent);

    static QString thumbnailPath(const QString &projectFile);
    static void saveThumbnail(const QString &projectFile);

public slots:
    void showHome();
    void refresh();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *) override;

private:
    void newProject(int shape);
    void openProject();
    void openRecent(const QString &path);
    void showRowMenu(const QString &path, const QPoint &globalPos);

    QLineEdit *m_search;
    QComboBox *m_sort;
    QListWidget *m_list;
    QLabel *m_empty;
};

#endif // HOMESCREEN_H
