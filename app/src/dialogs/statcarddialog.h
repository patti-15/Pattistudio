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

#include <functional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTimer;
class QToolButton;
class QVBoxLayout;
namespace Mlt {
class Producer;
}

// Patti'studio: the editor for a "How good is it" stat card. Every text,
// icon, size, color, effect, bar value and animation is here, in tabs, with
// a live preview.
class StatCardDialog : public QDialog
{
    Q_OBJECT
public:
    /// With editing, the card is already on the timeline: its length is the clip's.
    explicit StatCardDialog(const StatCard::Card &settings,
                            bool editing = false,
                            QWidget *parent = nullptr,
                            int playheadFrame = 0,
                            int sourceIn = 0,
                            int clipFrames = 0);
    StatCard::Card settings() const;

private:
    template<typename T>
    using Field = std::function<T &(StatCard::Card &)>;

    struct RowWidgets
    {
        QWidget *widget{nullptr};
        QLineEdit *icon{nullptr};
        QLineEdit *label{nullptr};
        QSpinBox *value{nullptr};
        QSpinBox *from{nullptr};
        QComboBox *verdict{nullptr};
        QPushButton *color{nullptr};
        QToolButton *highlight{nullptr};
        QLabel *arrow{nullptr};
        QSpinBox *valueB{nullptr};
        QSpinBox *valueC{nullptr};
    };

    QWidget *iconField(QLineEdit *edit, bool classBadge = false);
    void addScoreEditor(QFormLayout *form, int playhead, int sourceIn, int clipFrames);
    qint64 m_scoreTime{0};
    bool m_detailPreview{false};
    bool m_demoPoint{false};
    QDoubleSpinBox *m_boardCursor{nullptr};
    std::function<void(int)> m_refreshScore;
    // Each adds a labeled control for one setting to the form.
    QLineEdit *addText(QFormLayout *form, const QString &label, Field<QString> field);
    QDoubleSpinBox *addNumber(QFormLayout *form, const QString &label, Field<double> field,
                              double minimum, double maximum, double step,
                              const QString &suffix, bool restart = false);
    QSpinBox *addInteger(QFormLayout *form, const QString &label, Field<int> field, int minimum,
                         int maximum, const QString &suffix = QString());
    QCheckBox *addCheck(QFormLayout *form, const QString &label, Field<bool> field,
                        bool restart = false);
    QComboBox *addChoice(QFormLayout *form, const QString &label, Field<QString> field,
                         const QList<QPair<QString, QString>> &choices, bool restart = false);
    QPushButton *addColor(QFormLayout *form, const QString &label, Field<QColor> field);
    void addTextStyle(QFormLayout *form, std::function<StatCard::TextStyle &(StatCard::Card &)> style,
                      bool withAlign);
    void addAnimation(QFormLayout *form, const QString &label,
                      std::function<StatCard::Animation &(StatCard::Card &)> animation);
    void applyToControls(const StatCard::Card &card);
    void refreshStyles();
    void addRow(const StatCard::Row &row);
    void moveRowUp(QWidget *widget);
    void removeRow(QWidget *widget);
    void updateRowButtons();
    void updateRowKind();
    void changed();
    void replay();
    void showFrame();

    StatCard::Card m_settings;
    QList<std::function<void(StatCard::Card &)>> m_readers;
    QList<std::function<void(const StatCard::Card &)>> m_writers;
    QVBoxLayout *m_rowsLayout{nullptr};
    QList<RowWidgets> m_rows;
    QPushButton *m_addRow{nullptr};
    QLineEdit *m_thirdSide{nullptr}; // comparison cards: empty compares two sides
    QComboBox *m_styles{nullptr};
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
QString producerXml(const StatCard::Card &settings, int frames, QWidget *parent, int sourceIn = 0);
/// The panel shape image for clipping a layer to the card.
QString maskPath(const StatCard::Card &settings, QWidget *parent);
} // namespace StatCardClip

#endif // STATCARDDIALOG_H
