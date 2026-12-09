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

#ifndef NEWPROJECTDIALOG_H
#define NEWPROJECTDIALOG_H

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;

// Patti'studio (UI-006): New Project with the picture shape (16:9, 9:16, 1:1,
// 4:5), resolution and frame rate. Creates <folder>/<name>/<name>.mlt with a
// matching video mode, like the upstream start screen does.
class NewProjectDialog : public QDialog
{
    Q_OBJECT
public:
    enum Shape { Landscape16x9, Vertical9x16, Square1x1, Portrait4x5 };
    explicit NewProjectDialog(int shape = Landscape16x9, QWidget *parent = nullptr);

    // Creates the project and opens it in the editor; false if it failed.
    bool createProject();

private:
    QSize frameSize() const;
    void updateSummary();

    QLineEdit *m_name;
    QLineEdit *m_folder;
    QComboBox *m_shape;
    QComboBox *m_resolution;
    QComboBox *m_fps;
    QLabel *m_summary;
};

#endif // NEWPROJECTDIALOG_H
