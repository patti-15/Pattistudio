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

#ifndef TIERSDIALOG_H
#define TIERSDIALOG_H

#include "gamingtemplates.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;

// Patti'studio Gaming Toolkit: the Cheap / Mid / Expensive template settings.
class TiersDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TiersDialog(QWidget *parent = nullptr);

    GamingTemplates::Tiers value() const;
    void setValue(const GamingTemplates::Tiers &t);

private:
    struct ItemUi
    {
        QLineEdit *category{nullptr};
        QPushButton *color{nullptr};
        QLineEdit *media{nullptr};
        QDoubleSpinBox *mediaStart{nullptr};
        QDoubleSpinBox *cropLeft{nullptr}, *cropRight{nullptr}, *cropTop{nullptr}, *cropBottom{nullptr};
        QDoubleSpinBox *zoom{nullptr}, *offsetX{nullptr}, *offsetY{nullptr};
        QLineEdit *character{nullptr};
        QLineEdit *className{nullptr};
        QLineEdit *characterImage{nullptr};
        QLineEdit *equipmentImage{nullptr};
        QLineEdit *price{nullptr};
        QTableWidget *stats{nullptr};
    };

    QWidget *itemPage(ItemUi &ui);
    QWidget *lookPage();
    void reloadPresets();
    void accept() override;

    ItemUi m_items[3];
    QTabWidget *m_tabs{nullptr};
    QComboBox *m_layout{nullptr}, *m_align{nullptr}, *m_intro{nullptr}, *m_outro{nullptr};
    QDoubleSpinBox *m_seconds{nullptr}, *m_cardOpacity{nullptr}, *m_cardScale{nullptr}, *m_spacing{nullptr};
    QDoubleSpinBox *m_introSeconds{nullptr}, *m_outroSeconds{nullptr};
    QFontComboBox *m_font{nullptr};
    QSpinBox *m_titleSize{nullptr}, *m_textSize{nullptr}, *m_borderWidth{nullptr};
    QPushButton *m_background{nullptr}, *m_cardColor{nullptr}, *m_borderColor{nullptr};
    QCheckBox *m_borderCategory{nullptr};
    QLineEdit *m_priceFormat{nullptr};
    QComboBox *m_presets{nullptr};
};

#endif // TIERSDIALOG_H
