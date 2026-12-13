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

#ifndef STATCARDDIALOG_H
#define STATCARDDIALOG_H

#include "statcard.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QList>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTimer;
class QVBoxLayout;
namespace Mlt {
class Producer;
}

// Patti'studio: the editor for a "How good is it" stat card. Every text,
// icon, color, bar value and animation setting is here, with a live preview.
class StatCardDialog : public QDialog
{
    Q_OBJECT
public:
    /// With editing, the card is already on the timeline: its length is the clip's.
    explicit StatCardDialog(const StatCard::Card &settings,
                            bool editing = false,
                            QWidget *parent = nullptr);
    StatCard::Card settings() const;

private:
    struct RowWidgets
    {
        QWidget *widget{nullptr};
        QLineEdit *icon{nullptr};
        QLineEdit *label{nullptr};
        QSpinBox *value{nullptr};
        QSpinBox *from{nullptr};
        QComboBox *verdict{nullptr};
        QPushButton *color{nullptr};
    };

    QWidget *iconField(QLineEdit *edit);
    QPushButton *colorButton(const QColor &color);
    void addRow(const StatCard::Row &row);
    void removeRow(QWidget *widget);
    void updateRowButtons();
    void changed();
    void replay();
    void showFrame();

    StatCard::Card m_settings;
    QLineEdit *m_title{nullptr};
    QLineEdit *m_headerIcon{nullptr};
    QFontComboBox *m_font{nullptr};
    QComboBox *m_position{nullptr};
    QSpinBox *m_scale{nullptr};
    QDoubleSpinBox *m_duration{nullptr};
    QComboBox *m_effect{nullptr};
    QCheckBox *m_ticks{nullptr};
    QCheckBox *m_bounce{nullptr};
    QCheckBox *m_showValue{nullptr};
    QDoubleSpinBox *m_fillSeconds{nullptr};
    QDoubleSpinBox *m_stagger{nullptr};
    QSpinBox *m_radius{nullptr};
    QList<QPair<QPushButton *, QColor StatCard::Card::*>> m_colors;
    QVBoxLayout *m_rowsLayout{nullptr};
    QList<RowWidgets> m_rows;
    QPushButton *m_addRow{nullptr};
    QLabel *m_preview{nullptr};
    QTimer *m_timer{nullptr};
    QElapsedTimer m_clock;
    QSize m_previewFrame;
};

// Rendering a card into frames the timeline plays, and reading it back.
namespace StatCardClip {
/// The property on the clip's producer that holds the card settings (JSON).
extern const char *kProperty;
bool isCard(Mlt::Producer &producer);
bool readSettings(Mlt::Producer &producer, StatCard::Card *settings);
/// Renders the frames (or finds them from an earlier render) and returns
/// the folder, or an empty string if the user cancelled.
QString render(const StatCard::Card &settings, QWidget *parent);
QString render(const StatCard::Card &settings, const QSize &frame, double fps, QWidget *parent);
/// Frames are drawn at no more than 30 per second; each one shows this many
/// profile frames.
int frameRepeat(double fps);
/// Fixes the resource of a saved card clip (or its mask filter) whose frames
/// are gone, e.g. a project from another computer: renders them again.
/// Returns true if the resource changed.
bool fixResource(const QString &settingsJson, const QSize &frame, double fps, bool mask,
                 QString &resource);
/// MLT XML for a clip of the card, frames long.
QString producerXml(const StatCard::Card &settings, int frames, QWidget *parent);
/// The panel shape image for clipping a layer to the card.
QString maskPath(const StatCard::Card &settings, QWidget *parent);
} // namespace StatCardClip

#endif // STATCARDDIALOG_H
