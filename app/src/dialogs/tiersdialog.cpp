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

#include "tiersdialog.h"

#include "gamingdialogwidgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace GamingTemplates;
using namespace GamingDialog;

namespace {
const char *kKind = "tiers";

QDoubleSpinBox *seconds(double min, double max)
{
    auto s = new QDoubleSpinBox;
    s->setRange(min, max);
    s->setSingleStep(0.1);
    s->setDecimals(2);
    s->setSuffix(" s");
    return s;
}

QComboBox *motionCombo()
{
    auto c = new QComboBox;
    c->addItem(QObject::tr("None"), "none");
    c->addItem(QObject::tr("Fade"), "fade");
    c->addItem(QObject::tr("Slide"), "slide");
    c->addItem(QObject::tr("Zoom"), "zoom");
    return c;
}
} // namespace

TiersDialog::TiersDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Cheap / Mid / Expensive"));
    setWindowModality(Qt::ApplicationModal);
    auto layout = new QVBoxLayout(this);
    auto intro = new QLabel(tr("Compare three builds. Fill in only what you need: every field is optional. "
                               "Every card, picture and video goes on the timeline as its own part and "
                               "stays editable."));
    intro->setWordWrap(true);
    layout->addWidget(intro);
    m_tabs = new QTabWidget;
    for (int i = 0; i < 3; ++i)
        m_tabs->addTab(itemPage(m_items[i]), QString());
    m_tabs->addTab(lookPage(), tr("Layout and look"));
    layout->addWidget(m_tabs, 1);
    for (int i = 0; i < 3; ++i) {
        connect(m_items[i].category, &QLineEdit::textChanged, this, [this, i](const QString &text) {
            m_tabs->setTabText(i, text.isEmpty() ? tr("Build %1").arg(i + 1) : text);
        });
    }

    m_presets = new QComboBox;
    m_presets->setMinimumWidth(160);
    auto load = new QPushButton(tr("Load"));
    auto save = new QPushButton(tr("Save as Preset..."));
    auto remove = new QPushButton(tr("Delete"));
    auto presetRow = row({new QLabel(tr("Preset")), m_presets, load, save, remove});
    presetRow->layout()->addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding));
    layout->addWidget(presetRow);
    connect(load, &QPushButton::clicked, this, [this]() {
        if (!m_presets->currentText().isEmpty())
            setValue(Tiers::fromJson(loadPreset(kKind, m_presets->currentText())));
    });
    connect(save, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Save Preset"), tr("Name"), QLineEdit::Normal,
                                                   m_presets->currentText(), &ok)
                                 .trimmed();
        if (!ok || name.isEmpty())
            return;
        savePreset(kKind, name, value().toJson());
        reloadPresets();
        m_presets->setCurrentText(name);
    });
    connect(remove, &QPushButton::clicked, this, [this]() {
        if (m_presets->currentText().isEmpty())
            return;
        removePreset(kKind, m_presets->currentText());
        reloadPresets();
    });
    reloadPresets();

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Add to Timeline"));
    connect(buttons, &QDialogButtonBox::accepted, this, &TiersDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    setValue(lastTiers());
    resize(700, 760);
}

QWidget *TiersDialog::itemPage(ItemUi &ui)
{
    auto page = new QWidget;
    auto form = new QFormLayout(page);
    ui.category = new QLineEdit;
    ui.color = colorButton(this);
    form->addRow(tr("Category"), row({ui.category, ui.color}));
    ui.media = new QLineEdit;
    form->addRow(tr("Video or picture"),
                 fileRow(ui.media, this, tr("Videos and pictures (*.mp4 *.mkv *.mov *.avi *.webm *.m4v *.png *.jpg "
                                            "*.jpeg *.webp *.bmp);;All Files (*)")));
    ui.mediaStart = seconds(0, 36000);
    form->addRow(tr("Video starts at"), ui.mediaStart);
    ui.cropLeft = percent(0, 90);
    ui.cropRight = percent(0, 90);
    ui.cropTop = percent(0, 90);
    ui.cropBottom = percent(0, 90);
    form->addRow(tr("Crop left / right"), row({ui.cropLeft, ui.cropRight}));
    form->addRow(tr("Crop top / bottom"), row({ui.cropTop, ui.cropBottom}));
    ui.zoom = percent(10, 400, 5);
    ui.offsetX = percent(-100, 100);
    ui.offsetY = percent(-100, 100);
    form->addRow(tr("Scale"), ui.zoom);
    form->addRow(tr("Position X / Y"), row({ui.offsetX, ui.offsetY}));
    ui.character = new QLineEdit;
    ui.className = new QLineEdit;
    form->addRow(tr("Character"), ui.character);
    form->addRow(tr("Class"), ui.className);
    ui.characterImage = new QLineEdit;
    ui.equipmentImage = new QLineEdit;
    form->addRow(tr("Character picture"), fileRow(ui.characterImage, this, imageFilter()));
    form->addRow(tr("Equipment screenshot"), fileRow(ui.equipmentImage, this, imageFilter()));
    ui.price = new QLineEdit;
    ui.price->setPlaceholderText(tr("For example 12500"));
    form->addRow(tr("Price"), ui.price);

    ui.stats = new QTableWidget(0, 2);
    ui.stats->setHorizontalHeaderLabels({tr("Stat"), tr("Value")});
    ui.stats->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui.stats->verticalHeader()->hide();
    ui.stats->setMinimumHeight(130);
    auto add = new QPushButton(tr("Add Stat"));
    auto removeStat = new QPushButton(tr("Remove Stat"));
    auto table = ui.stats;
    connect(add, &QPushButton::clicked, this, [table]() {
        table->insertRow(table->rowCount());
        table->setItem(table->rowCount() - 1, 0, new QTableWidgetItem);
        table->setItem(table->rowCount() - 1, 1, new QTableWidgetItem);
        table->editItem(table->item(table->rowCount() - 1, 0));
    });
    connect(removeStat, &QPushButton::clicked, this, [table]() {
        const int r = table->currentRow() >= 0 ? table->currentRow() : table->rowCount() - 1;
        if (r >= 0)
            table->removeRow(r);
    });
    auto statsBox = new QWidget;
    auto statsLayout = new QVBoxLayout(statsBox);
    statsLayout->setContentsMargins(0, 0, 0, 0);
    statsLayout->addWidget(ui.stats);
    auto statButtons = row({add, removeStat});
    statButtons->layout()->addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding));
    statsLayout->addWidget(statButtons);
    form->addRow(tr("Stats"), statsBox);

    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(page);
    return scroll;
}

QWidget *TiersDialog::lookPage()
{
    auto page = new QWidget;
    auto form = new QFormLayout(page);
    m_layout = new QComboBox;
    m_layout->addItem(tr("Triple: three columns with video and card"), "triple");
    m_layout->addItem(tr("Sequential: one build after another"), "sequential");
    m_layout->addItem(tr("Comparison cards: three cards side by side"), "cards");
    form->addRow(tr("Layout"), m_layout);
    m_seconds = seconds(1, 600);
    form->addRow(tr("Duration"), m_seconds);
    auto durationNote = new QLabel(tr("Sequential: the time of each build."));
    durationNote->setStyleSheet("QLabel { color: #8c8c96; }");
    form->addRow(QString(), durationNote);
    m_font = new QFontComboBox;
    form->addRow(tr("Font"), m_font);
    m_titleSize = new QSpinBox;
    m_textSize = new QSpinBox;
    for (auto s : {m_titleSize, m_textSize}) {
        s->setRange(8, 300);
        s->setSuffix(" px");
    }
    form->addRow(tr("Category size"), m_titleSize);
    form->addRow(tr("Text size"), m_textSize);
    m_align = new QComboBox;
    m_align->addItem(tr("Left"), "left");
    m_align->addItem(tr("Center"), "center");
    m_align->addItem(tr("Right"), "right");
    form->addRow(tr("Text alignment"), m_align);
    m_background = colorButton(this);
    form->addRow(tr("Background"), m_background);
    m_cardColor = colorButton(this);
    m_cardOpacity = percent(0, 100, 5);
    form->addRow(tr("Card color / opacity"), row({m_cardColor, m_cardOpacity}));
    m_borderCategory = new QCheckBox(tr("Category color"));
    m_borderColor = colorButton(this);
    m_borderWidth = new QSpinBox;
    m_borderWidth->setRange(0, 40);
    m_borderWidth->setSuffix(" px");
    connect(m_borderCategory, &QCheckBox::toggled, m_borderColor, &QWidget::setDisabled);
    form->addRow(tr("Border"), row({m_borderCategory, m_borderColor, m_borderWidth}));
    m_cardScale = percent(40, 150, 5);
    form->addRow(tr("Card size"), m_cardScale);
    m_spacing = percent(0, 10, 0.5);
    form->addRow(tr("Spacing"), m_spacing);
    m_priceFormat = new QLineEdit;
    m_priceFormat->setToolTip(tr("{price} is replaced with the price, for example \"{price} gold\" or \"$ {price}\"."));
    form->addRow(tr("Price format"), m_priceFormat);
    m_intro = motionCombo();
    m_introSeconds = seconds(0, 10);
    m_outro = motionCombo();
    m_outroSeconds = seconds(0, 10);
    form->addRow(tr("Intro animation"), row({m_intro, m_introSeconds}));
    form->addRow(tr("Outro animation"), row({m_outro, m_outroSeconds}));
    return page;
}

Tiers TiersDialog::value() const
{
    Tiers t;
    for (int i = 0; i < 3; ++i) {
        const ItemUi &ui = m_items[i];
        TierItem &item = t.items[i];
        item.category = ui.category->text().trimmed();
        item.color = buttonColor(ui.color);
        item.media = ui.media->text();
        item.mediaStart = ui.mediaStart->value();
        item.cropLeft = ui.cropLeft->value();
        item.cropRight = ui.cropRight->value();
        item.cropTop = ui.cropTop->value();
        item.cropBottom = ui.cropBottom->value();
        item.zoom = ui.zoom->value() / 100.0;
        item.offsetX = ui.offsetX->value() / 100.0;
        item.offsetY = ui.offsetY->value() / 100.0;
        item.character = ui.character->text().trimmed();
        item.className = ui.className->text().trimmed();
        item.characterImage = ui.characterImage->text();
        item.equipmentImage = ui.equipmentImage->text();
        item.price = ui.price->text().trimmed();
        for (int r = 0; r < ui.stats->rowCount(); ++r) {
            const QString name = ui.stats->item(r, 0) ? ui.stats->item(r, 0)->text().trimmed() : QString();
            const QString v = ui.stats->item(r, 1) ? ui.stats->item(r, 1)->text().trimmed() : QString();
            if (!name.isEmpty() || !v.isEmpty())
                item.stats.append({name, v});
        }
    }
    t.layout = m_layout->currentData().toString();
    t.seconds = m_seconds->value();
    t.font = m_font->currentFont().family();
    t.titleSize = m_titleSize->value();
    t.textSize = m_textSize->value();
    t.align = m_align->currentData().toString();
    t.background = buttonColor(m_background);
    t.cardColor = buttonColor(m_cardColor);
    t.cardOpacity = m_cardOpacity->value() / 100.0;
    t.borderColor = m_borderCategory->isChecked() ? QStringLiteral("category")
                                                  : buttonColor(m_borderColor).name(QColor::HexArgb);
    t.borderWidth = m_borderWidth->value();
    t.cardScale = m_cardScale->value() / 100.0;
    t.spacing = m_spacing->value() / 100.0;
    t.priceFormat = m_priceFormat->text();
    t.intro = m_intro->currentData().toString();
    t.introSeconds = m_introSeconds->value();
    t.outro = m_outro->currentData().toString();
    t.outroSeconds = m_outroSeconds->value();
    return t;
}

void TiersDialog::setValue(const Tiers &t)
{
    for (int i = 0; i < 3; ++i) {
        ItemUi &ui = m_items[i];
        const TierItem &item = t.items[i];
        ui.category->setText(item.category);
        m_tabs->setTabText(i, item.category.isEmpty() ? tr("Build %1").arg(i + 1) : item.category);
        setButtonColor(ui.color, item.color);
        ui.media->setText(item.media);
        ui.mediaStart->setValue(item.mediaStart);
        ui.cropLeft->setValue(item.cropLeft);
        ui.cropRight->setValue(item.cropRight);
        ui.cropTop->setValue(item.cropTop);
        ui.cropBottom->setValue(item.cropBottom);
        ui.zoom->setValue(item.zoom * 100);
        ui.offsetX->setValue(item.offsetX * 100);
        ui.offsetY->setValue(item.offsetY * 100);
        ui.character->setText(item.character);
        ui.className->setText(item.className);
        ui.characterImage->setText(item.characterImage);
        ui.equipmentImage->setText(item.equipmentImage);
        ui.price->setText(item.price);
        ui.stats->setRowCount(0);
        for (const auto &stat : item.stats) {
            const int r = ui.stats->rowCount();
            ui.stats->insertRow(r);
            ui.stats->setItem(r, 0, new QTableWidgetItem(stat.first));
            ui.stats->setItem(r, 1, new QTableWidgetItem(stat.second));
        }
    }
    m_layout->setCurrentIndex(std::max(0, m_layout->findData(t.layout)));
    m_seconds->setValue(t.seconds);
    m_font->setCurrentFont(QFont(t.font));
    m_titleSize->setValue(t.titleSize);
    m_textSize->setValue(t.textSize);
    m_align->setCurrentIndex(std::max(0, m_align->findData(t.align)));
    setButtonColor(m_background, t.background);
    setButtonColor(m_cardColor, t.cardColor);
    m_cardOpacity->setValue(t.cardOpacity * 100);
    const bool category = t.borderColor == QLatin1String("category");
    m_borderCategory->setChecked(category);
    m_borderColor->setDisabled(category);
    setButtonColor(m_borderColor, category ? QColor(224, 31, 61) : QColor(t.borderColor));
    m_borderWidth->setValue(t.borderWidth);
    m_cardScale->setValue(t.cardScale * 100);
    m_spacing->setValue(t.spacing * 100);
    m_priceFormat->setText(t.priceFormat);
    m_intro->setCurrentIndex(std::max(0, m_intro->findData(t.intro)));
    m_introSeconds->setValue(t.introSeconds);
    m_outro->setCurrentIndex(std::max(0, m_outro->findData(t.outro)));
    m_outroSeconds->setValue(t.outroSeconds);
}

void TiersDialog::reloadPresets()
{
    const QString current = m_presets->currentText();
    m_presets->clear();
    m_presets->addItems(presetNames(kKind));
    m_presets->setCurrentText(current);
}

void TiersDialog::accept()
{
    const auto t = value();
    const QString error = build(t);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, windowTitle(), error);
        return;
    }
    saveLastTiers(t);
    QDialog::accept();
}
