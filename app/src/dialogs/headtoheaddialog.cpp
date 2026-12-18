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

#include "headtoheaddialog.h"

#include "mltcontroller.h"
#include "widgets/timespinbox.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

using namespace GamingTemplates;

namespace {

const char *kKind = "headToHead";

QColor buttonColor(QPushButton *b)
{
    return b->property("color").value<QColor>();
}

void setButtonColor(QPushButton *b, const QColor &c)
{
    b->setProperty("color", c);
    b->setText(c.name(QColor::HexRgb).toUpper());
    b->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; border: 1px solid #555;"
                                    " border-radius: 4px; padding: 3px 10px; }")
                         .arg(c.name(), c.lightness() > 140 ? "#000" : "#fff"));
}

QPushButton *colorButton(QWidget *parent)
{
    auto b = new QPushButton(parent);
    QObject::connect(b, &QPushButton::clicked, b, [b, parent]() {
        const QColor c = QColorDialog::getColor(buttonColor(b), parent);
        if (c.isValid())
            setButtonColor(b, c);
    });
    return b;
}

QDoubleSpinBox *percent(double min, double max, double step = 1)
{
    auto s = new QDoubleSpinBox;
    s->setRange(min, max);
    s->setSingleStep(step);
    s->setDecimals(1);
    s->setSuffix(" %");
    return s;
}

QWidget *row(std::initializer_list<QWidget *> widgets)
{
    auto w = new QWidget;
    auto l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    for (auto x : widgets)
        l->addWidget(x);
    return w;
}

QWidget *fileRow(QLineEdit *edit, QWidget *parent, const QString &filter, std::function<void(const QString &)> picked = {})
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

const QString kVideoFilter = QObject::tr("Videos (*.mp4 *.mkv *.mov *.avi *.webm *.m4v *.flv *.ts);;All Files (*)");
const QString kImageFilter = QObject::tr("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif);;All Files (*)");

} // namespace

HeadToHeadDialog::HeadToHeadDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Head to Head"));
    setWindowModality(Qt::ApplicationModal);
    auto layout = new QVBoxLayout(this);
    auto intro = new QLabel(tr("Two gameplay videos side by side, each with its own timer. Set where each "
                               "player starts and finishes; the timers run from the start frames, and a "
                               "player who finishes first holds the last frame. Every part goes on its own "
                               "track and stays editable."));
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto tabs = new QTabWidget;
    tabs->addTab(playerPage(m_a), tr("Player A"));
    tabs->addTab(playerPage(m_b), tr("Player B"));
    tabs->addTab(stylePage(), tr("Look"));
    tabs->addTab(resultsPage(), tr("Results"));
    layout->addWidget(tabs, 1);

    m_summary = new QLabel;
    m_summary->setStyleSheet("QLabel { color: #e01f3d; font-weight: bold; padding: 4px; }");
    layout->addWidget(m_summary);

    // Presets: saved settings for the next video.
    m_presets = new QComboBox;
    m_presets->setMinimumWidth(160);
    auto load = new QPushButton(tr("Load"));
    auto save = new QPushButton(tr("Save as Preset..."));
    auto remove = new QPushButton(tr("Delete"));
    auto presetRow = row({new QLabel(tr("Preset")), m_presets, load, save, remove});
    presetRow->layout()->addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding));
    layout->addWidget(presetRow);
    connect(load, &QPushButton::clicked, this, [this]() {
        if (m_presets->currentText().isEmpty())
            return;
        // A preset keeps the look and the layout; the videos and times stay.
        auto h = HeadToHead::fromJson(loadPreset(kKind, m_presets->currentText()));
        auto now = value();
        h.a.video = now.a.video;
        h.a.start = now.a.start;
        h.a.end = now.a.end;
        h.b.video = now.b.video;
        h.b.start = now.b.start;
        h.b.end = now.b.end;
        setValue(h);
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
    connect(buttons, &QDialogButtonBox::accepted, this, &HeadToHeadDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    setValue(lastHeadToHead());
    resize(720, 760);
}

HeadToHeadDialog::~HeadToHeadDialog() = default;

QWidget *HeadToHeadDialog::playerPage(PlayerUi &ui)
{
    auto page = new QWidget;
    auto form = new QFormLayout(page);
    ui.video = new QLineEdit;
    form->addRow(tr("Gameplay video"), fileRow(ui.video, this, kVideoFilter, [this, &ui](const QString &path) {
                     openVideo(ui, path);
                 }));

    ui.start = new TimeSpinBox;
    ui.end = new TimeSpinBox;
    ui.startThumb = new QLabel;
    ui.endThumb = new QLabel;
    for (auto t : {ui.startThumb, ui.endThumb}) {
        t->setFixedSize(192, 108);
        t->setAlignment(Qt::AlignCenter);
        t->setStyleSheet("QLabel { background: #111; border: 1px solid #333; color: #777; }");
    }
    auto times = new QWidget;
    auto grid = new QGridLayout(times);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->addWidget(new QLabel(tr("Start (race begins)")), 0, 0);
    grid->addWidget(new QLabel(tr("Finish")), 0, 1);
    grid->addWidget(ui.start, 1, 0);
    grid->addWidget(ui.end, 1, 1);
    grid->addWidget(ui.startThumb, 2, 0);
    grid->addWidget(ui.endThumb, 2, 1);
    form->addRow(tr("Sync"), times);
    ui.raceTime = new QLabel;
    form->addRow(tr("Time"), ui.raceTime);
    ui.thumbTimer = new QTimer(this);
    ui.thumbTimer->setSingleShot(true);
    ui.thumbTimer->setInterval(150);
    connect(ui.thumbTimer, &QTimer::timeout, this, [this, &ui]() { updateThumbs(ui); });
    for (auto s : {ui.start, ui.end})
        connect(s, &QSpinBox::valueChanged, this, [this, &ui]() {
            ui.thumbTimer->start();
            updateSummary();
        });

    ui.name = new QLineEdit;
    ui.detail = new QLineEdit;
    ui.detail->setPlaceholderText(tr("Character or class"));
    ui.showName = new QCheckBox(tr("Show"));
    ui.showDetail = new QCheckBox(tr("Show"));
    ui.showTimer = new QCheckBox(tr("Show the timer"));
    form->addRow(tr("Player name"), row({ui.name, ui.showName}));
    form->addRow(tr("Character / class"), row({ui.detail, ui.showDetail}));
    form->addRow(QString(), ui.showTimer);
    connect(ui.name, &QLineEdit::textChanged, this, &HeadToHeadDialog::updateSummary);
    ui.picture = new QLineEdit;
    ui.icon = new QLineEdit;
    form->addRow(tr("Picture (optional)"), fileRow(ui.picture, this, kImageFilter));
    form->addRow(tr("Class icon (optional)"), fileRow(ui.icon, this, kImageFilter));
    ui.color = colorButton(this);
    form->addRow(tr("Player color"), ui.color);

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
    auto note = new QLabel(tr("The video keeps its shape (never stretched) inside its half; scale it up "
                              "to fill the half, or crop the edges."));
    note->setWordWrap(true);
    note->setStyleSheet("QLabel { color: #8c8c96; }");
    form->addRow(note);

    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(page);
    return scroll;
}

QWidget *HeadToHeadDialog::stylePage()
{
    auto page = new QWidget;
    auto form = new QFormLayout(page);
    m_layout = new QComboBox;
    m_layout->addItem(tr("Side by side"), "side");
    m_layout->addItem(tr("Top and bottom"), "stacked");
    form->addRow(tr("Layout"), m_layout);
    m_font = new QFontComboBox;
    form->addRow(tr("Font"), m_font);
    m_nameSize = new QSpinBox;
    m_detailSize = new QSpinBox;
    m_timerSize = new QSpinBox;
    for (auto s : {m_nameSize, m_detailSize, m_timerSize}) {
        s->setRange(8, 300);
        s->setSuffix(" px");
    }
    form->addRow(tr("Name size"), m_nameSize);
    form->addRow(tr("Character / class size"), m_detailSize);
    form->addRow(tr("Timer size"), m_timerSize);
    m_textPosition = new QComboBox;
    m_textPosition->addItem(tr("Names on top, timer at the bottom"), "top");
    m_textPosition->addItem(tr("Names at the bottom, timer on top"), "bottom");
    form->addRow(tr("Text position"), m_textPosition);
    m_background = colorButton(this);
    m_divider = colorButton(this);
    m_dividerWidth = new QSpinBox;
    m_dividerWidth->setRange(0, 60);
    m_dividerWidth->setSuffix(" px");
    form->addRow(tr("Background"), m_background);
    form->addRow(tr("Divider color / width"), row({m_divider, m_dividerWidth}));
    m_finished = new QComboBox;
    m_finished->addItem(tr("Unchanged"), "none");
    m_finished->addItem(tr("Darker"), "dim");
    m_finished->addItem(tr("Gray and darker"), "gray");
    m_finishedText = new QLineEdit;
    m_finishedText->setPlaceholderText(tr("No label"));
    form->addRow(tr("Finished player"), m_finished);
    form->addRow(tr("Finished label"), m_finishedText);
    return page;
}

QWidget *HeadToHeadDialog::resultsPage()
{
    auto page = new QWidget;
    auto form = new QFormLayout(page);
    m_results = new QCheckBox(tr("Show a results screen after the race"));
    form->addRow(m_results);
    m_resultsTitle = new QLineEdit;
    form->addRow(tr("Title"), m_resultsTitle);
    m_resultsSeconds = new QDoubleSpinBox;
    m_resultsSeconds->setRange(0.5, 60);
    m_resultsSeconds->setSuffix(" s");
    form->addRow(tr("Duration"), m_resultsSeconds);
    m_fadeSeconds = new QDoubleSpinBox;
    m_fadeSeconds->setRange(0, 10);
    m_fadeSeconds->setSingleStep(0.1);
    m_fadeSeconds->setSuffix(" s");
    form->addRow(tr("Fade in"), m_fadeSeconds);
    m_winner = new QComboBox;
    m_winner->addItem(tr("Automatic (faster time)"), -1);
    m_winner->addItem(tr("Player A"), 0);
    m_winner->addItem(tr("Player B"), 1);
    form->addRow(tr("Winner"), m_winner);
    connect(m_winner, &QComboBox::currentIndexChanged, this, &HeadToHeadDialog::updateSummary);
    auto note = new QLabel(tr("The names, times, difference and winner are text on the timeline: change "
                              "their wording, colors and timing in Effect Controls afterwards."));
    note->setWordWrap(true);
    note->setStyleSheet("QLabel { color: #8c8c96; }");
    form->addRow(note);
    return page;
}

void HeadToHeadDialog::openVideo(PlayerUi &ui, const QString &path)
{
    ui.producer.reset();
    if (!path.isEmpty()) {
        auto p = std::make_shared<Mlt::Producer>(MLT.profile(), path.toUtf8().constData());
        if (p->is_valid()) {
            ui.producer = p;
            const int last = std::max(0, p->get_length() - 1);
            ui.start->setMaximum(last);
            ui.end->setMaximum(last);
            if (ui.end->value() <= ui.start->value() || ui.end->value() > last)
                ui.end->setValue(last);
        } else {
            QMessageBox::warning(this, windowTitle(), tr("Could not open %1.").arg(QFileInfo(path).fileName()));
        }
    }
    updateThumbs(ui);
    updateSummary();
}

void HeadToHeadDialog::updateThumbs(PlayerUi &ui)
{
    const QPair<QLabel *, int> thumbs[2] = {{ui.startThumb, ui.start->value()}, {ui.endThumb, ui.end->value()}};
    for (const auto &t : thumbs) {
        if (!ui.producer) {
            t.first->setPixmap(QPixmap());
            t.first->setText(tr("No video"));
            continue;
        }
        const QImage image = MLT.image(*ui.producer, t.second, 192, 108);
        t.first->setPixmap(QPixmap::fromImage(image));
    }
}

void HeadToHeadDialog::updateSummary()
{
    const auto h = value();
    for (auto pair : {std::make_pair(&m_a, &h.a), std::make_pair(&m_b, &h.b)})
        pair.first->raceTime->setText(pair.second->raceSeconds() > 0 ? formatTime(pair.second->raceSeconds())
                                                                     : tr("Set the finish after the start"));
    const double ta = h.a.raceSeconds(), tb = h.b.raceSeconds();
    if (ta <= 0 || tb <= 0) {
        m_summary->setText(tr("Choose both videos and set where each player starts and finishes."));
        return;
    }
    const int winner = h.winner >= 0 ? h.winner : h.autoWinner();
    const QString nameA = h.a.name.isEmpty() ? tr("Player A") : h.a.name;
    const QString nameB = h.b.name.isEmpty() ? tr("Player B") : h.b.name;
    m_summary->setText(tr("%1 %2  vs  %3 %4   (%5)   %6")
                           .arg(nameA, formatTime(ta), nameB, formatTime(tb), formatDifference(ta - tb),
                                winner < 0 ? tr("Tie") : tr("Winner: %1").arg(winner ? nameB : nameA)));
}

void HeadToHeadDialog::reloadPresets()
{
    const QString current = m_presets->currentText();
    m_presets->clear();
    m_presets->addItems(presetNames(kKind));
    m_presets->setCurrentText(current);
}

HeadToHead HeadToHeadDialog::value() const
{
    HeadToHead h;
    const double fps = MLT.profile().fps();
    auto read = [fps](const PlayerUi &ui, Player &p) {
        p.video = ui.video->text();
        p.start = ui.start->value() / fps;
        p.end = ui.end->value() / fps;
        p.name = ui.name->text();
        p.detail = ui.detail->text();
        p.picture = ui.picture->text();
        p.icon = ui.icon->text();
        p.color = buttonColor(ui.color);
        p.cropLeft = ui.cropLeft->value();
        p.cropRight = ui.cropRight->value();
        p.cropTop = ui.cropTop->value();
        p.cropBottom = ui.cropBottom->value();
        p.zoom = ui.zoom->value() / 100.0;
        p.offsetX = ui.offsetX->value() / 100.0;
        p.offsetY = ui.offsetY->value() / 100.0;
        p.showName = ui.showName->isChecked();
        p.showDetail = ui.showDetail->isChecked();
        p.showTimer = ui.showTimer->isChecked();
    };
    read(m_a, h.a);
    read(m_b, h.b);
    h.layout = m_layout->currentData().toString();
    h.style.font = m_font->currentFont().family();
    h.style.nameSize = m_nameSize->value();
    h.style.detailSize = m_detailSize->value();
    h.style.timerSize = m_timerSize->value();
    h.style.textPosition = m_textPosition->currentData().toString();
    h.style.background = buttonColor(m_background);
    h.style.divider = buttonColor(m_divider);
    h.style.dividerWidth = m_dividerWidth->value();
    h.finished = m_finished->currentData().toString();
    h.finishedText = m_finishedText->text();
    h.results = m_results->isChecked();
    h.resultsTitle = m_resultsTitle->text();
    h.resultsSeconds = m_resultsSeconds->value();
    h.fadeSeconds = m_fadeSeconds->value();
    h.winner = m_winner->currentData().toInt();
    return h;
}

void HeadToHeadDialog::setValue(const HeadToHead &h)
{
    const double fps = MLT.profile().fps();
    auto write = [this, fps](PlayerUi &ui, const Player &p) {
        ui.video->setText(p.video);
        ui.start->setMaximum(std::numeric_limits<int>::max() / 2);
        ui.end->setMaximum(std::numeric_limits<int>::max() / 2);
        ui.start->setValue(qRound(p.start * fps));
        ui.end->setValue(qRound(p.end * fps));
        ui.name->setText(p.name);
        ui.detail->setText(p.detail);
        ui.picture->setText(p.picture);
        ui.icon->setText(p.icon);
        setButtonColor(ui.color, p.color);
        ui.cropLeft->setValue(p.cropLeft);
        ui.cropRight->setValue(p.cropRight);
        ui.cropTop->setValue(p.cropTop);
        ui.cropBottom->setValue(p.cropBottom);
        ui.zoom->setValue(p.zoom * 100);
        ui.offsetX->setValue(p.offsetX * 100);
        ui.offsetY->setValue(p.offsetY * 100);
        ui.showName->setChecked(p.showName);
        ui.showDetail->setChecked(p.showDetail);
        ui.showTimer->setChecked(p.showTimer);
        if (!p.video.isEmpty() && QFileInfo::exists(p.video)) {
            const int start = ui.start->value(), end = ui.end->value();
            openVideo(ui, p.video);
            ui.start->setValue(start);
            ui.end->setValue(end);
        } else {
            ui.video->clear();
            openVideo(ui, QString());
        }
    };
    write(m_a, h.a);
    write(m_b, h.b);
    m_layout->setCurrentIndex(std::max(0, m_layout->findData(h.layout)));
    m_font->setCurrentFont(QFont(h.style.font));
    m_nameSize->setValue(h.style.nameSize);
    m_detailSize->setValue(h.style.detailSize);
    m_timerSize->setValue(h.style.timerSize);
    m_textPosition->setCurrentIndex(std::max(0, m_textPosition->findData(h.style.textPosition)));
    setButtonColor(m_background, h.style.background);
    setButtonColor(m_divider, h.style.divider);
    m_dividerWidth->setValue(h.style.dividerWidth);
    m_finished->setCurrentIndex(std::max(0, m_finished->findData(h.finished)));
    m_finishedText->setText(h.finishedText);
    m_results->setChecked(h.results);
    m_resultsTitle->setText(h.resultsTitle);
    m_resultsSeconds->setValue(h.resultsSeconds);
    m_fadeSeconds->setValue(h.fadeSeconds);
    m_winner->setCurrentIndex(std::max(0, m_winner->findData(h.winner)));
    updateSummary();
}

void HeadToHeadDialog::accept()
{
    const auto h = value();
    const QString error = build(h);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, windowTitle(), error);
        return;
    }
    saveLastHeadToHead(h);
    QDialog::accept();
}
