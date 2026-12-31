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

#ifndef HEADTOHEADDIALOG_H
#define HEADTOHEADDIALOG_H

#include "gamingtemplates.h"

#include <QDialog>

#include <memory>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTimer;
class TimeSpinBox;
namespace Mlt {
class Producer;
}

// Patti'studio Gaming Toolkit: the Head to Head template settings. The
// template is put on the timeline as separately editable parts.
class HeadToHeadDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HeadToHeadDialog(QWidget *parent = nullptr);
    ~HeadToHeadDialog() override;

    GamingTemplates::HeadToHead value() const;
    void setValue(const GamingTemplates::HeadToHead &h);

private:
    struct PlayerUi
    {
        QLineEdit *video{nullptr};
        TimeSpinBox *start{nullptr};
        TimeSpinBox *end{nullptr};
        QLabel *startThumb{nullptr};
        QLabel *endThumb{nullptr};
        QLabel *raceTime{nullptr};
        QLineEdit *name{nullptr};
        QLineEdit *detail{nullptr};
        QLineEdit *picture{nullptr};
        QLineEdit *icon{nullptr};
        QPushButton *color{nullptr};
        QDoubleSpinBox *cropLeft{nullptr}, *cropRight{nullptr}, *cropTop{nullptr}, *cropBottom{nullptr};
        QDoubleSpinBox *zoom{nullptr}, *offsetX{nullptr}, *offsetY{nullptr};
        QCheckBox *showName{nullptr}, *showDetail{nullptr}, *showTimer{nullptr};
        std::shared_ptr<Mlt::Producer> producer;
        QTimer *thumbTimer{nullptr};
    };

    QWidget *playerPage(PlayerUi &ui);
    QWidget *stylePage();
    void applyLook(int index);
    QWidget *resultsPage();
    void openVideo(PlayerUi &ui, const QString &path);
    void updateThumbs(PlayerUi &ui);
    void updateSummary();
    void reloadPresets();
    void accept() override;

    PlayerUi m_a, m_b;
    QFontComboBox *m_font{nullptr};
    QSpinBox *m_nameSize{nullptr}, *m_detailSize{nullptr}, *m_timerSize{nullptr}, *m_dividerWidth{nullptr};
    QComboBox *m_textPosition{nullptr}, *m_layout{nullptr}, *m_finished{nullptr}, *m_winner{nullptr};
    QPushButton *m_background{nullptr}, *m_divider{nullptr};
    QLineEdit *m_finishedText{nullptr}, *m_resultsTitle{nullptr};
    QCheckBox *m_results{nullptr};
    QDoubleSpinBox *m_resultsSeconds{nullptr}, *m_fadeSeconds{nullptr};
    QLabel *m_summary{nullptr};
    QComboBox *m_presets{nullptr};
    QComboBox *m_look{nullptr}; // Patti'studio: graphics preset
};

#endif // HEADTOHEADDIALOG_H
