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

#ifndef SIMPLEEXPORTDIALOG_H
#define SIMPLEEXPORTDIALOG_H

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;

namespace Mlt {
class Properties;
}

// Patti'studio (UI-007): the simple Export window. A few plain choices
// (name, folder, resolution, quality, codec, format, frame rate, audio) that
// become an export preset for the existing export engine. The full export
// panel stays available under "Advanced".
class SimpleExportDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SimpleExportDialog(QWidget *parent = nullptr);

    QString fileName() const;
    // Fills preset with the chosen settings (export panel preset keys).
    void fillPreset(Mlt::Properties &preset) const;
    bool advancedRequested() const { return m_advanced; }
    bool isHardwareCodec() const;
    QString videoCodec() const;

private:
    void updateEstimate();
    void applyPreset(int index);
    void browse();
    QSize outputSize() const;

    QLineEdit *m_name;
    QLineEdit *m_folder;
    QComboBox *m_resolution;
    QComboBox *m_quality;
    QComboBox *m_codec;
    QComboBox *m_format;
    QComboBox *m_fps;
    QComboBox *m_preset;
    bool m_applyingPreset{false};
    QCheckBox *m_audio;
    QLabel *m_estimate;
    bool m_advanced{false};
};

#endif // SIMPLEEXPORTDIALOG_H
