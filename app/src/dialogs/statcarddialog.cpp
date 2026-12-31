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

#include "statcarddialog.h"

#include "Logger.h"
#include "mltcontroller.h"
#include "settings.h"
#include "shotcut_mlt_properties.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QImageWriter>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QSpinBox>
#include <QTabWidget>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <atomic>
#include <filesystem>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>

static const int kMaxRows = 8;

static void setButtonColor(QPushButton *button, const QColor &color)
{
    button->setProperty("color", color);
    button->setText(color.isValid() ? QString() : QObject::tr("Auto"));
    button->setStyleSheet(color.isValid() ? QStringLiteral("background: %1; border: 1px solid #555;")
                                                .arg(color.name(QColor::HexArgb))
                                          : QStringLiteral("font-size: 9px;"));
}

static QFormLayout *newPage(QTabWidget *tabs, const QString &title)
{
    auto scroll = new QScrollArea(tabs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto page = new QWidget(scroll);
    auto form = new QFormLayout(page);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    scroll->setWidget(page);
    tabs->addTab(scroll, title);
    return form;
}

static void addHeading(QFormLayout *form, const QString &text)
{
    auto label = new QLabel(QStringLiteral("<b>%1</b>").arg(text));
    label->setContentsMargins(0, form->rowCount() ? 10 : 0, 0, 2);
    form->addRow(label);
}

StatCardDialog::StatCardDialog(const StatCard::Card &settings, bool editing, QWidget *parent,
                               int playheadFrame, int sourceIn, int clipFrames)
    : QDialog(parent)
    , m_settings(settings)
{
    using namespace StatCard;
    QString kindName = tr("Stat Card");
    for (const auto &kind : kinds())
        if (kind.first == settings.kind && kind.first != "stats")
            kindName = kind.second;
    setWindowTitle(editing ? tr("Edit %1").arg(kindName) : kindName);
    const QString kind = settings.kind;
    const bool board = kind == "scoreboard";
    setMinimumSize(board ? 960 : 1280, board ? 600 : 720);
    // The preview has the project's shape (16:9, 9:16, 1:1...).
    m_previewFrame = QSize(MLT.profile().width(), MLT.profile().height());
    if (m_previewFrame.isEmpty())
        m_previewFrame = QSize(1920, 1080);
    m_previewFrame.scale(960, 960, Qt::KeepAspectRatio);
    m_timer = new QTimer(this);
    m_timer->setInterval(33);
    connect(m_timer, &QTimer::timeout, this, &StatCardDialog::showFrame);

    auto mainLayout = new QHBoxLayout(this);
    auto tabs = new QTabWidget(this);
    tabs->setMinimumWidth(board ? 560 : 700);
    mainLayout->addWidget(tabs, 0);

    // Content
    {
        auto form = newPage(tabs, tr("Content"));
        // Looks: built-in themes and the user's own saved styles.
        auto looks = new QWidget(this);
        auto looksLayout = new QHBoxLayout(looks);
        looksLayout->setContentsMargins(0, 0, 0, 0);
        if (board)
            looksLayout->setSpacing(4);
        auto themeBox = new QComboBox(this);
        themeBox->addItem(tr("Theme..."));
        // Patti'studio: small palette samples, with the full preview on selection.
        themeBox->setIconSize(QSize(56, 20));
        for (const auto &theme : themes()) {
            auto sample = Card::defaultsFor(kind);
            applyTheme(sample, theme.first);
            QPixmap swatch(56, 20);
            swatch.fill(sample.panelColor);
            QPainter p(&swatch);
            p.fillRect(0, 0, 4, 20, sample.borderColor);
            p.fillRect(9, 5, 39, 4, sample.barFillColor);
            p.fillRect(9, 12, 26, 3, sample.accentColor.isValid() ? sample.accentColor : sample.titleStyle.color);
            p.end();
            themeBox->addItem(QIcon(swatch), theme.second, theme.first);
        }
        connect(themeBox, &QComboBox::activated, this, [this, themeBox](int index) {
            if (index <= 0)
                return;
            Card card = this->settings();
            applyTheme(card, themeBox->itemData(index).toString());
            applyToControls(card);
            themeBox->setCurrentIndex(0);
        });
        looksLayout->addWidget(themeBox, 1);
        m_styles = new QComboBox(this);
        if (board) {
            for (auto box : {themeBox, m_styles}) {
                box->setMinimumContentsLength(7);
                box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            }
        }
        connect(m_styles, &QComboBox::activated, this, [this](int index) {
            if (index <= 0)
                return;
            const QJsonObject styles = QJsonDocument::fromJson(
                                           QSettings().value("statCard/styles").toByteArray())
                                           .object();
            Card card = this->settings();
            applyStyle(card, styles.value(m_styles->itemText(index)).toObject());
            applyToControls(card);
            m_styles->setCurrentIndex(0);
        });
        looksLayout->addWidget(m_styles, 1);
        auto saveStyle = new QToolButton(this);
        saveStyle->setText(board ? tr("Save...") : tr("Save style..."));
        saveStyle->setToolTip(tr("Keep this look to use on the next cards of a series"));
        connect(saveStyle, &QToolButton::clicked, this, [this]() {
            bool ok = false;
            const QString name = QInputDialog::getText(this, tr("Save Style"),
                                                       tr("Name of this style:"),
                                                       QLineEdit::Normal, QString(), &ok)
                                     .trimmed();
            if (!ok || name.isEmpty())
                return;
            QJsonObject styles = QJsonDocument::fromJson(
                                     QSettings().value("statCard/styles").toByteArray())
                                     .object();
            styles[name] = styleJson(this->settings());
            QSettings().setValue("statCard/styles",
                                 QJsonDocument(styles).toJson(QJsonDocument::Compact));
            refreshStyles();
        });
        looksLayout->addWidget(saveStyle);
        auto moreStyles = new QToolButton(this);
        moreStyles->setText(tr("Styles"));
        moreStyles->setPopupMode(QToolButton::InstantPopup);
        auto stylesMenu = new QMenu(moreStyles);
        stylesMenu->addAction(tr("Delete a saved style..."), this, [this]() {
            QJsonObject styles = QJsonDocument::fromJson(
                                     QSettings().value("statCard/styles").toByteArray())
                                     .object();
            if (styles.isEmpty())
                return;
            bool ok = false;
            const QString name = QInputDialog::getItem(this, tr("Delete Style"),
                                                       tr("Style to delete:"), styles.keys(), 0,
                                                       false, &ok);
            if (!ok || name.isEmpty())
                return;
            styles.remove(name);
            QSettings().setValue("statCard/styles",
                                 QJsonDocument(styles).toJson(QJsonDocument::Compact));
            refreshStyles();
        });
        stylesMenu->addSeparator();
        stylesMenu->addAction(tr("Export this style to a file..."), this, [this]() {
            QString path = QFileDialog::getSaveFileName(this, tr("Export Style"),
                                                        Settings.savePath(),
                                                        tr("Stat Card style (*.statcard.json)"));
            if (path.isEmpty())
                return;
            if (!path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive))
                path += QStringLiteral(".statcard.json");
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly)) {
                QMessageBox::warning(this, tr("Export Style"), file.errorString());
                return;
            }
            QJsonObject json = styleJson(this->settings());
            json["pattistudioStatCardStyle"] = 1;
            file.write(QJsonDocument(json).toJson());
        });
        stylesMenu->addAction(tr("Import a style file..."), this, [this]() {
            const QString path = QFileDialog::getOpenFileName(this, tr("Import Style"),
                                                              Settings.openPath(),
                                                              tr("Stat Card style (*.json)"));
            if (path.isEmpty())
                return;
            QFile file(path);
            QJsonParseError error;
            const QJsonDocument doc = file.open(QIODevice::ReadOnly)
                                          ? QJsonDocument::fromJson(file.readAll(), &error)
                                          : QJsonDocument();
            if (!doc.isObject() || !doc.object().contains("pattistudioStatCardStyle")) {
                QMessageBox::warning(this, tr("Import Style"),
                                     tr("This file is not a Stat Card style."));
                return;
            }
            Card card = this->settings();
            applyStyle(card, doc.object());
            applyToControls(card);
            // Keep it with the saved styles, named after the file.
            QJsonObject styles = QJsonDocument::fromJson(
                                     QSettings().value("statCard/styles").toByteArray())
                                     .object();
            QString name = QFileInfo(path).fileName();
            name.remove(QRegularExpression(QStringLiteral("(\\.statcard)?\\.json$"),
                                              QRegularExpression::CaseInsensitiveOption));
            styles[name] = doc.object();
            QSettings().setValue("statCard/styles",
                                 QJsonDocument(styles).toJson(QJsonDocument::Compact));
            refreshStyles();
        });
        moreStyles->setMenu(stylesMenu);
        looksLayout->addWidget(moreStyles);
        refreshStyles();
        form->addRow(tr("Look"), looks);
        if (!board)
            addText(form, kind == "guest" ? tr("Name") : tr("Title"),
                    [](Card &c) -> QString & { return c.title; });
        // An icon field bound to a text setting.
        auto addIcon = [this, form](const QString &label, Field<QString> field) {
            auto edit = new QLineEdit(field(m_settings), this);
            connect(edit, &QLineEdit::textChanged, this, &StatCardDialog::changed);
            m_readers << [edit, field](Card &c) { field(c) = edit->text().trimmed(); };
            m_writers << [edit, field](const Card &c) {
                edit->setText(field(const_cast<Card &>(c)));
            };
            form->addRow(label, iconField(edit, m_settings.kind == "scoreboard"));
        };
        if (!board)
            addIcon(kind == "guest" ? tr("Icon") : tr("Title icon"),
                    [](Card &c) -> QString & { return c.headerIcon; });
        if (board) {
            addIcon(tr("Left class icon"), [](Card &c) -> QString & { return c.iconA; });
            addIcon(tr("Right class icon"), [](Card &c) -> QString & { return c.iconB; });
            addScoreEditor(form, playheadFrame, sourceIn, clipFrames);
        } else if (kind == "versus") {
            addHeading(form, tr("Sides"));
            for (int side = 0; side < 3; ++side) {
                auto edit = new QLineEdit(m_settings.sides.value(side), this);
                edit->setPlaceholderText(side == 2 ? tr("Empty: compare two") : QString());
                connect(edit, &QLineEdit::textChanged, this, &StatCardDialog::replay);
                auto iconEdit = new QLineEdit(m_settings.sideIcons.value(side), this);
                connect(iconEdit, &QLineEdit::textChanged, this, &StatCardDialog::changed);
                auto color = new QPushButton(this);
                color->setFixedSize(34, 22);
                setButtonColor(color, m_settings.sideColors.value(side));
                connect(color, &QPushButton::clicked, this, [this, color]() {
                    const QColor chosen = QColorDialog::getColor(
                        color->property("color").value<QColor>(), this, tr("Choose Side Color"));
                    if (chosen.isValid()) {
                        setButtonColor(color, chosen);
                        changed();
                    }
                });
                if (side == 2)
                    m_thirdSide = edit;
                auto line = new QWidget(this);
                auto lineLayout = new QHBoxLayout(line);
                lineLayout->setContentsMargins(0, 0, 0, 0);
                auto icon = iconField(iconEdit);
                icon->setFixedWidth(100);
                lineLayout->addWidget(icon);
                lineLayout->addWidget(edit, 1);
                lineLayout->addWidget(color);
                form->addRow(tr("Side %1").arg(side + 1), line);
                m_readers << [edit, iconEdit, color, side](Card &c) {
                    while (c.sides.size() < 3)
                        c.sides << QString();
                    while (c.sideIcons.size() < 3)
                        c.sideIcons << QString();
                    while (c.sideColors.size() < 3)
                        c.sideColors << QColor();
                    c.sides[side] = edit->text().trimmed();
                    c.sideIcons[side] = iconEdit->text().trimmed();
                    c.sideColors[side] = color->property("color").value<QColor>();
                    if (side == 2 && c.sides.at(2).isEmpty()) {
                        c.sides = c.sides.mid(0, 2); // compare two
                        c.sideIcons = c.sideIcons.mid(0, 2);
                    }
                };
                m_writers << [edit, iconEdit, color, side](const Card &c) {
                    edit->setText(c.sides.value(side));
                    iconEdit->setText(c.sideIcons.value(side));
                    setButtonColor(color, c.sideColors.value(side));
                };
                connect(edit, &QLineEdit::textChanged, this, [this]() { updateRowKind(); });
            }
            addCheck(form, tr("Show the winner at the end"),
                     [](Card &c) -> bool & { return c.showWinner; }, true);
        } else if (kind == "verdict") {
            addHeading(form, tr("Verdict"));
            auto tier = addChoice(form, tr("Tier"), [](Card &c) -> QString & { return c.tier; },
                                  {{"S", "S"}, {"A", "A"}, {"B", "B"}, {"C", "C"}, {"D", "D"},
                                   {"F", "F"}, {"", tr("None")}},
                                  true);
            tier->setToolTip(tr("The big letter. Each tier has its own color."));
            addText(form, tr("Stamp"), [](Card &c) -> QString & { return c.verdictText; })
                ->setPlaceholderText(tr("e.g. WORTH IT!  NOT WORTH IT  BUFFED  NERFED"));
            addCheck(form, tr("Good news (green stamp; off: red)"),
                     [](Card &c) -> bool & { return c.verdictGood; });
            addText(form, tr("Line under it"), [](Card &c) -> QString & { return c.subtitle; });
        } else if (kind == "match") {
            addHeading(form, tr("Match"));
            addText(form, tr("Round"), [](Card &c) -> QString & { return c.roundLabel; })
                ->setPlaceholderText(tr("e.g. PART 3 - SEMI FINAL"));
            addText(form, tr("Player 1"), [](Card &c) -> QString & { return c.playerA; });
            addText(form, tr("Team 1"), [](Card &c) -> QString & { return c.teamA; });
            addIcon(tr("Icon 1"), [](Card &c) -> QString & { return c.iconA; });
            addText(form, tr("Player 2"), [](Card &c) -> QString & { return c.playerB; });
            addText(form, tr("Team 2"), [](Card &c) -> QString & { return c.teamB; });
            addIcon(tr("Icon 2"), [](Card &c) -> QString & { return c.iconB; });
            addInteger(form, tr("Score 1"), [](Card &c) -> int & { return c.scoreA; }, 0, 99);
            addInteger(form, tr("Score 2"), [](Card &c) -> int & { return c.scoreB; }, 0, 99);
            auto winner = new QComboBox(this);
            winner->addItem(tr("Not shown"), 0);
            winner->addItem(tr("Player 1"), 1);
            winner->addItem(tr("Player 2"), 2);
            winner->setCurrentIndex(qBound(0, m_settings.winner, 2));
            connect(winner, &QComboBox::currentIndexChanged, this, &StatCardDialog::replay);
            m_readers << [winner](Card &c) { c.winner = winner->currentData().toInt(); };
            m_writers << [winner](const Card &c) { winner->setCurrentIndex(qBound(0, c.winner, 2)); };
            form->addRow(tr("Winner"), winner);
            for (int side = 0; side < 2; ++side)
                addColor(form, tr("Color %1").arg(side + 1), [side](Card &c) -> QColor & {
                    while (c.sideColors.size() < 3)
                        c.sideColors << QColor("#4fa3ff");
                    return c.sideColors[side];
                });
        } else if (kind == "guest") {
            addText(form, tr("Word over the name"), [](Card &c) -> QString & { return c.tag; })
                ->setPlaceholderText(tr("e.g. WITH, GUEST, FEAT."));
            addText(form, tr("Line under the name"),
                    [](Card &c) -> QString & { return c.subtitle; })
                ->setPlaceholderText(tr("e.g. Ranger main, EU server"));
        }
        const bool hasRows = kind == "stats" || kind == "versus";
        auto statsHeading = new QLabel(QStringLiteral("<b>%1</b>").arg(tr("Stats")), this);
        form->addRow(statsHeading);
        auto header = new QLabel(kind == "versus"
                                     ? tr("Icon  ·  Name  ·  Value of side 1, 2 (and 3)")
                                     : tr("Icon (emoji or image)  ·  Name  ·  From → Value (0-100)  ·  "
                                          "Bar color  ·  Badge  ·  ★ Key stat"),
                                 this);
        header->setStyleSheet("color: #9a9aa4;");
        form->addRow(header);
        auto rowsWidget = new QWidget(this);
        m_rowsLayout = new QVBoxLayout(rowsWidget);
        m_rowsLayout->setContentsMargins(0, 0, 0, 0);
        m_rowsLayout->setSpacing(4);
        form->addRow(rowsWidget);
        m_addRow = new QPushButton(tr("Add stat"), this);
        connect(m_addRow, &QPushButton::clicked, this, [this]() {
            addRow({QStringLiteral("⭐"), tr("New stat"), 50,
                    m_settings.kind == "versus" ? int(StatCard::NoVerdict) : 1, 0, QColor()});
            changed();
        });
        auto after = new QPushButton(tr("Make the After card: current values become the start"),
                                     this);
        after->setToolTip(tr("For a Before/After pair: every bar will start from the value it has "
                             "now. Then type the new values."));
        connect(after, &QPushButton::clicked, this, [this]() {
            for (auto &r : m_rows)
                r.from->setValue(r.value->value());
            replay();
        });
        // Patti'studio (Empatti brief): the arrows come from the data. Up when
        // the new value is higher than where the bar starts, down when lower,
        // a neutral dot when equal; double arrows like the channel's cards.
        auto arrows = new QPushButton(tr("Arrows from the change"), this);
        arrows->setToolTip(tr("Set every stat's badge from Before (bar start) and the value: "
                              "▲▲ higher, ▼▼ lower, ● unchanged"));
        connect(arrows, &QPushButton::clicked, this, [this]() {
            for (auto &r : m_rows) {
                const int v = StatCard::verdictForChange(r.from->value(), r.value->value());
                r.verdict->setCurrentIndex(qMax(0, r.verdict->findData(v)));
            }
            changed();
        });
        auto rowButtons = new QWidget(this);
        auto rowButtonsLayout = new QHBoxLayout(rowButtons);
        rowButtonsLayout->setContentsMargins(0, 0, 0, 0);
        rowButtonsLayout->addWidget(m_addRow);
        rowButtonsLayout->addWidget(after);
        rowButtonsLayout->addWidget(arrows);
        rowButtonsLayout->addStretch(1);
        form->addRow(rowButtons);
        after->setVisible(kind == "stats");
        arrows->setVisible(kind == "stats");
        statsHeading->setVisible(hasRows);
        header->setVisible(hasRows);
        rowsWidget->setVisible(hasRows);
        rowButtons->setVisible(hasRows);
        addHeading(form, tr("Clip"));
        auto length = addNumber(form, tr("Length"),
                                [](Card &c) -> double & { return c.durationSeconds; }, 1.0,
                                board ? 7200.0 : 60.0,
                                0.5, tr(" s"));
        if (board && !editing) {
            auto limit = [this](double duration) {
                const double fps = MLT.profile().fps();
                m_boardCursor->setMaximum((qRound(duration * fps) - 1) / fps);
                m_refreshScore(qRound(m_boardCursor->value() * fps));
            };
            limit(length->value());
            connect(length, &QDoubleSpinBox::valueChanged, this, limit);
        }
        if (editing) {
            length->setEnabled(false);
            length->setToolTip(tr("Drag the end of the clip on the timeline to change its length."));
        }
        addChoice(form, tr("Position"), [](Card &c) -> QString & { return c.position; },
                  {{"center", tr("Center")}, {"left", tr("Left")}, {"right", tr("Right")}});
        auto scale = new QSpinBox(this);
        scale->setRange(20, 300);
        scale->setSuffix(QStringLiteral(" %"));
        scale->setValue(qRound(m_settings.scale * 100));
        connect(scale, &QSpinBox::valueChanged, this, &StatCardDialog::changed);
        m_readers << [scale](Card &c) { c.scale = scale->value() / 100.0; };
        m_writers << [scale](const Card &c) { scale->setValue(qRound(c.scale * 100)); };
        form->addRow(tr("Card size"), scale);
    }

    if (board) {
        auto numbers = newPage(tabs, tr("Numbers"));
        addTextStyle(numbers, [](Card &c) -> TextStyle & { return c.valueStyle; }, false);
        addChoice(numbers, tr("Separator"), [](Card &c) -> QString & { return c.separator; },
                  {{"-", "-"}, {":", ":"}, {"/", "/"}, {"", tr("None")}});
        auto motion = newPage(tabs, tr("Score change"));
        addChoice(motion, tr("Animation"), [](Card &c) -> QString & { return c.scoreMotion; },
                  {{"pop", tr("Pop")}, {"roll", tr("Roll up")}, {"fade", tr("Crossfade")},
                   {"cut", tr("Instant")}}, true);
        addNumber(motion, tr("Duration"), [](Card &c) -> double & { return c.scoreSeconds; },
                  0.05, 2, 0.05, tr(" s"), true);
        addCheck(motion, tr("Flash the scoring side"),
                 [](Card &c) -> bool & { return c.scoreFlash; }, true);
        auto layout = newPage(tabs, tr("Layout"));
        addNumber(layout, tr("Side inset"), [](Card &c) -> double & { return c.insetX; },
                  0, 45, 0.5, tr(" %"));
        addNumber(layout, tr("Bottom inset"), [](Card &c) -> double & { return c.insetY; },
                  0, 90, 0.5, tr(" %"));
        addNumber(layout, tr("Width"), [](Card &c) -> double & { return c.panelWidth; },
                  85, 180, 5, tr(" %"));
        addNumber(layout, tr("Icon size"), [](Card &c) -> double & { return c.iconSize; },
                  20, 160, 5, tr(" %"));
        addColor(layout, tr("Left accent"), [](Card &c) -> QColor & { return c.upColor; });
        addColor(layout, tr("Right accent"), [](Card &c) -> QColor & { return c.downColor; });
        addInteger(layout, tr("Corner radius"), [](Card &c) -> int & { return c.radius; }, 0, 54);
        addNumber(layout, tr("Border"), [](Card &c) -> double & { return c.borderWidth; },
                  0, 12, 0.5, tr(" px"));
        addNumber(layout, tr("Background opacity"), [](Card &c) -> double & { return c.panelOpacity; },
                  0, 100, 1, tr(" %"));
    }
    // Text
    if (!board) {
        auto form = newPage(tabs, tr("Text"));
        addHeading(form, tr("Title"));
        addTextStyle(form, [](Card &c) -> TextStyle & { return c.titleStyle; }, true);
        addHeading(form, tr("Stat names"));
        addTextStyle(form, [](Card &c) -> TextStyle & { return c.labelStyle; }, true);
        addHeading(form, tr("Numbers"));
        addCheck(form, tr("Show the number"), [](Card &c) -> bool & { return c.showValue; });
        addInteger(form, tr("Full bar shows"), [](Card &c) -> int & { return c.valueMax; }, 1,
                   10000);
        addText(form, tr("Before the number"), [](Card &c) -> QString & { return c.valuePrefix; });
        addText(form, tr("After the number"), [](Card &c) -> QString & { return c.valueSuffix; })
            ->setPlaceholderText(tr("e.g. %  or  /10"));
        addTextStyle(form, [](Card &c) -> TextStyle & { return c.valueStyle; }, true);
    }

    // Sizes
    if (!board) {
        auto form = newPage(tabs, tr("Sizes"));
        const QString pc = QStringLiteral(" %");
        addNumber(form, tr("Card width"), [](Card &c) -> double & { return c.panelWidth; }, 40,
                  250, 5, pc);
        addNumber(form, tr("Inner margin"), [](Card &c) -> double & { return c.padding; }, 0, 400,
                  10, pc);
        addNumber(form, tr("Space between stats"),
                  [](Card &c) -> double & { return c.rowSpacing; }, 0, 500, 10, pc);
        addNumber(form, tr("Title height"), [](Card &c) -> double & { return c.titleHeight; }, 30,
                  300, 5, pc);
        addNumber(form, tr("Icon size"), [](Card &c) -> double & { return c.iconSize; }, 0, 300, 5,
                  pc);
        addNumber(form, tr("Bar height"), [](Card &c) -> double & { return c.barHeight; }, 20, 300,
                  5, pc);
        addNumber(form, tr("Badge size"), [](Card &c) -> double & { return c.badgeSize; }, 20, 300,
                  5, pc);
        addInteger(form, tr("Card corner radius"), [](Card &c) -> int & { return c.radius; }, 0,
                   80);
        addNumber(form, tr("Card border"), [](Card &c) -> double & { return c.borderWidth; }, 0,
                  20, 0.5, tr(" px"));
        addInteger(form, tr("Bar corner radius"), [](Card &c) -> int & { return c.barRadius; }, 0,
                   40);
        addNumber(form, tr("Bar border"), [](Card &c) -> double & { return c.barBorder; }, 0, 10,
                  0.5, tr(" px"));
    }

    // Bars
    if (!board) {
        auto form = newPage(tabs, tr("Bars"));
        QList<QPair<QString, QString>> effects;
        for (const auto &effect : barEffects())
            effects << qMakePair(effect, barEffectName(effect));
        addChoice(form, tr("Effect"), [](Card &c) -> QString & { return c.barEffect; }, effects,
                  true);
        addColor(form, tr("Fill color"), [](Card &c) -> QColor & { return c.barFillColor; });
        addColor(form, tr("Background"), [](Card &c) -> QColor & { return c.barTrackColor; });
        addNumber(form, tr("Fill time"), [](Card &c) -> double & { return c.fillSeconds; }, 0, 10,
                  0.1, tr(" s"), true);
        addNumber(form, tr("Delay between bars"),
                  [](Card &c) -> double & { return c.staggerSeconds; }, 0, 3, 0.05, tr(" s"), true);
        addCheck(form, tr("Spring past the value and settle"),
                 [](Card &c) -> bool & { return c.bounce; }, true);
        addCheck(form, tr("Tick marks"), [](Card &c) -> bool & { return c.ticks; });
        addInteger(form, tr("Tick sections"), [](Card &c) -> int & { return c.tickCount; }, 2, 40)
            ->setToolTip(tr("Also the number of cells of the Segments effect (up to 20)"));
        addHeading(form, tr("Before and after"));
        addCheck(form, tr("Show the change: old level, green gain, red loss, +/- difference"),
                 [](Card &c) -> bool & { return c.showChange; }, true)
            ->setToolTip(tr("Each stat moves from its Before value to its value. Set the arrows "
                            "with \"Arrows from the change\" on the Stats page."));
        addCheck(form, tr("Hide the values (?.?): a card waiting for votes"),
                 [](Card &c) -> bool & { return c.hiddenValues; }, true);
    }

    // Icons & badges
    if (!board) {
        auto form = newPage(tabs, tr("Icons && Badges"));
        addHeading(form, tr("Icons"));
        addChoice(form, tr("Box"), [](Card &c) -> QString & { return c.iconShape; }, iconShapes());
        addColor(form, tr("Box color"), [](Card &c) -> QColor & { return c.iconBoxColor; });
        addChoice(form, tr("Effect"), [](Card &c) -> QString & { return c.iconEffect; },
                  iconEffects(), true);
        addHeading(form, tr("Badges"));
        addChoice(form, tr("Effect"), [](Card &c) -> QString & { return c.badgeEffect; },
                  badgeEffects(), true);
        addColor(form, tr("Up arrows"), [](Card &c) -> QColor & { return c.upColor; });
        addColor(form, tr("Down arrows"), [](Card &c) -> QColor & { return c.downColor; });
    }

    // Panel
    {
        auto form = newPage(tabs, tr("Panel"));
        addColor(form, tr("Panel color"), [](Card &c) -> QColor & { return c.panelColor; });
        auto effects = panelEffects();
        if (board)
            effects.removeIf([](const auto &choice) {
                return choice.first != "none" && choice.first != "gradient"
                       && choice.first != "glass" && choice.first != "arena";
            });
        else
            effects.removeIf([](const auto &choice) { return choice.first == "arena"; });
        addChoice(form, tr("Panel style"), [](Card &c) -> QString & { return c.panelEffect; }, effects);
        auto image = new QLineEdit(m_settings.panelImage, this);
        image->setPlaceholderText(tr("None: the panel color"));
        connect(image, &QLineEdit::textChanged, this, &StatCardDialog::changed);
        m_readers << [image](Card &c) { c.panelImage = image->text().trimmed(); };
        m_writers << [image](const Card &c) { image->setText(c.panelImage); };
        form->addRow(tr("Panel picture"), iconField(image));
        image->setPlaceholderText(tr("None: the panel color"));
        image->setToolTip(tr("An image file drawn inside the panel, behind the stats"));
        addNumber(form, tr("Picture opacity"),
                  [](Card &c) -> double & { return c.panelImageOpacity; }, 0, 100, 5,
                  QStringLiteral(" %"));
        addColor(form, tr("Borders"), [](Card &c) -> QColor & { return c.borderColor; });
        if (!board) {
            addColor(form, tr("Accent light"), [](Card &c) -> QColor & { return c.accentColor; })
                ->setToolTip(tr("The glow of the Metal edge panel and the tint of its light pass"));
            addCheck(form, tr("Light pass across the card when the bars are full"),
                     [](Card &c) -> bool & { return c.panelShine; }, true);
            addCheck(form, tr("Box behind the title"), [](Card &c) -> bool & { return c.titleBox; });
            addColor(form, tr("Title box color"), [](Card &c) -> QColor & { return c.titleBoxColor; });
        }
    }

    // Animation
    if (!board) {
        auto form = newPage(tabs, tr("Animation"));
        auto note = new QLabel(tr("How each part comes in. Delays count from when the card (or, "
                                  "for stats, their own row) starts."),
                               this);
        note->setWordWrap(true);
        note->setStyleSheet("color: #9a9aa4;");
        form->addRow(note);
        addAnimation(form, tr("Card"), [](Card &c) -> Animation & { return c.panelAnim; });
        addAnimation(form, tr("Title"), [](Card &c) -> Animation & { return c.titleAnim; });
        addAnimation(form, tr("Icons"), [](Card &c) -> Animation & { return c.iconAnim; });
        addAnimation(form, tr("Stat names"), [](Card &c) -> Animation & { return c.labelAnim; });
        addAnimation(form, tr("Badges"), [](Card &c) -> Animation & { return c.badgeAnim; });
        addAnimation(form, tr("Card leaves at the end (delay = empty time after it is gone)"),
                     [](Card &c) -> Animation & { return c.exitAnim; });
    }

    // Preview and buttons on the right.
    auto right = new QVBoxLayout;
    m_preview = new QLabel(this);
    m_preview->setMinimumSize(board ? QSize(320, 210) : m_previewFrame / 1.8);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setStyleSheet("background: #101014; border: 1px solid #303036;");
    right->addWidget(m_preview, 1);
    if (board) {
        auto detail = new QCheckBox(tr("Enlarge scoreboard preview"), this);
        detail->setChecked(true);
        m_detailPreview = true;
        connect(detail, &QCheckBox::toggled, this, [this](bool enabled) {
            m_detailPreview = enabled;
            changed();
        });
        right->addWidget(detail);
    }
    auto hint = new QLabel(tr("Tip: put a video on the track above the card and Alt+click that "
                              "track's header: the video becomes the card's background."),
                           this);
    hint->setWordWrap(true);
    if (board)
        hint->setText(tr("Place the playhead on a kill and choose Edit Scoreboard. "
                         "Only the changed number animates. Later score entries stay fixed."));
    hint->setStyleSheet("color: #9a9aa4;");
    right->addWidget(hint);
    auto buttonsRow = new QHBoxLayout;
    auto replayButton = new QPushButton(tr("Replay animation"), this);
    connect(replayButton, &QPushButton::clicked, this, &StatCardDialog::replay);
    buttonsRow->addWidget(replayButton);
    if (board) {
        auto demo = new QPushButton(tr("Preview +1"), this);
        demo->setToolTip(tr("Test a score change without adding it to the history."));
        connect(demo, &QPushButton::clicked, this, [this]() {
            replay();
            m_demoPoint = true;
        });
        buttonsRow->addWidget(demo);
    }
    auto resetButton = new QPushButton(tr("Reset style to the gray template"), this);
    if (board)
        resetButton->setText(tr("Reset scoreboard style"));
    resetButton->setToolTip(tr("Keeps the title and stats, resets everything else"));
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        // The text and stats stay; the look goes back to this kind's start.
        Card reset = this->settings();
        applyStyle(reset, styleJson(Card::defaultsFor(reset.kind)));
        applyToControls(reset);
    });
    buttonsRow->addWidget(resetButton);
    buttonsRow->addStretch(1);
    right->addLayout(buttonsRow);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Apply"));
    buttons->button(QDialogButtonBox::Ok)->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    right->addWidget(buttons);
    mainLayout->addLayout(right, 1);

    for (const auto &row : m_settings.rows)
        addRow(row);
    updateRowButtons();
    replay();
}

// Patti'studio: the editor owns a working copy. Apply commits all changes
// as one undoable replacement, while Cancel leaves the timeline untouched.
void StatCardDialog::addScoreEditor(QFormLayout *form, int playhead, int sourceIn, int clipFrames)
{
    const double fps = MLT.profile().fps();
    auto micros = [fps](int frame) { return qRound64(frame * 1000000.0 / fps); };
    auto timecode = [fps](int frame) {
        const int ms = qRound(frame * 1000.0 / fps);
        return QStringLiteral("%1:%2.%3").arg(ms / 60000, 2, 10, QChar('0'))
            .arg(ms / 1000 % 60, 2, 10, QChar('0')).arg(ms % 1000, 3, 10, QChar('0'));
    };
    const int last = clipFrames > 0 ? clipFrames - 1 : qRound(7200 * fps) - 1;
    const int here = qBound(0, playhead, last);
    auto time = new QDoubleSpinBox(this);
    time->setObjectName("scoreboardTime");
    m_boardCursor = time;
    time->setDecimals(3);
    time->setRange(0, last / fps);
    time->setSingleStep(1 / fps);
    time->setSuffix(tr(" s"));
    time->setKeyboardTracking(false);
    auto jump = new QPushButton(tr("Playhead · %1").arg(timecode(here)), this);
    jump->setEnabled(clipFrames > 0);
    auto line = new QHBoxLayout;
    line->addWidget(time);
    line->addWidget(jump);
    form->addRow(tr("Time in clip"), line);
    auto a = new QSpinBox(this);
    auto b = new QSpinBox(this);
    auto score = new QHBoxLayout;
    for (auto spin : {a, b}) {
        spin->setRange(0, 999);
        spin->setKeyboardTracking(false);
        spin->setAlignment(Qt::AlignCenter);
        spin->setStyleSheet("QSpinBox { font-size: 22px; font-weight: bold; padding: 4px; }");
        score->addWidget(spin, 1);
        auto plus = new QPushButton(spin == a ? tr("Left +1") : tr("Right +1"), this);
        plus->setAutoDefault(false);
        connect(plus, &QPushButton::clicked, spin, &QSpinBox::stepUp);
        score->addWidget(plus);
        if (spin == a)
            score->addSpacing(20);
    }
    form->addRow(tr("Score from here"), score);
    auto note = new QLabel(tr("Changing a number adds a score at this time. Earlier scores and "
                              "later entries stay unchanged. Select a row to correct it."), this);
    note->setWordWrap(true);
    form->addRow(note);
    auto history = new QTableWidget(0, 3, this);
    history->setObjectName("scoreboardHistory");
    history->setAlternatingRowColors(true);
    history->setShowGrid(false);
    history->setStyleSheet("QTableWidget::item { padding: 3px 6px; }"
                           "QTableWidget::item:selected { background: #354c61; color: white; }");
    history->setHorizontalHeaderLabels({tr("Time in clip"), tr("Left"), tr("Right")});
    history->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    history->verticalHeader()->hide();
    history->setEditTriggers(QAbstractItemView::NoEditTriggers);
    history->setSelectionBehavior(QAbstractItemView::SelectRows);
    history->setSelectionMode(QAbstractItemView::SingleSelection);
    history->setMinimumHeight(130);
    form->addRow(tr("Score history"), history);
    auto remove = new QPushButton(tr("Remove change at this time"), this);
    form->addRow(QString(), remove);
    auto refresh = [this, time, a, b, history, remove, micros, timecode, sourceIn, last, fps](int frame) {
        const QSignalBlocker blockTime(time), blockA(a), blockB(b), blockTable(history);
        frame = qBound(0, frame, qRound(time->maximum() * fps));
        time->setValue(frame / fps);
        m_scoreTime = micros(sourceIn + frame);
        const auto current = m_settings.scoreAt(m_scoreTime);
        a->setValue(current.first);
        b->setValue(current.second);
        remove->setEnabled(m_scoreTime > 0 && m_settings.scores.contains(m_scoreTime));
        history->setRowCount(0);
        auto row = [&](int at, StatCard::Score value) {
            const int n = history->rowCount();
            history->insertRow(n);
            auto stamp = new QTableWidgetItem(timecode(at));
            stamp->setData(Qt::UserRole, at);
            history->setItem(n, 0, stamp);
            history->setItem(n, 1, new QTableWidgetItem(QString::number(value.first)));
            history->setItem(n, 2, new QTableWidgetItem(QString::number(value.second)));
            if (at == frame) {
                history->selectRow(n);
                history->scrollToItem(stamp);
            }
        };
        row(0, m_settings.scoreAt(micros(sourceIn)));
        for (auto i = m_settings.scores.cbegin(); i != m_settings.scores.cend(); ++i) {
            const int at = qRound(i.key() * fps / 1000000) - sourceIn;
            if (at > 0 && at <= last && at <= qRound(time->maximum() * fps))
                row(at, i.value());
        }
        replay();
    };
    connect(time, &QDoubleSpinBox::valueChanged, this, [=](double seconds) {
        refresh(qBound(0, qRound(seconds * fps), last));
    });
    m_refreshScore = refresh;
    connect(jump, &QPushButton::clicked, this, [=]() { refresh(here); });
    connect(history, &QTableWidget::cellClicked, this, [=](int row, int) {
        refresh(history->item(row, 0)->data(Qt::UserRole).toInt());
    });
    auto record = [this, a, b, refresh, time, fps]() {
        m_settings.setScore(m_scoreTime, {a->value(), b->value()});
        refresh(qRound(time->value() * fps));
    };
    connect(a, &QSpinBox::valueChanged, this, record);
    connect(b, &QSpinBox::valueChanged, this, record);
    connect(remove, &QPushButton::clicked, this, [this, refresh, time, fps]() {
        m_settings.scores.remove(m_scoreTime);
        refresh(qRound(time->value() * fps));
    });
    refresh(here);
}

void StatCardDialog::applyToControls(const StatCard::Card &card)
{
    m_timer->stop();
    for (const auto &writer : std::as_const(m_writers))
        writer(card);
    replay();
}

void StatCardDialog::refreshStyles()
{
    const QJsonObject styles = QJsonDocument::fromJson(
                                   QSettings().value("statCard/styles").toByteArray())
                                   .object();
    m_styles->clear();
    m_styles->addItem(styles.isEmpty() ? tr("No saved styles") : tr("My styles..."));
    for (const auto &name : styles.keys())
        m_styles->addItem(name);
    m_styles->setEnabled(!styles.isEmpty());
}

QLineEdit *StatCardDialog::addText(QFormLayout *form, const QString &label, Field<QString> field)
{
    auto edit = new QLineEdit(field(m_settings), this);
    connect(edit, &QLineEdit::textChanged, this, &StatCardDialog::changed);
    m_readers << [edit, field](StatCard::Card &c) { field(c) = edit->text(); };
    m_writers << [edit, field](const StatCard::Card &c) {
        edit->setText(field(const_cast<StatCard::Card &>(c)));
    };
    form->addRow(label, edit);
    return edit;
}

QDoubleSpinBox *StatCardDialog::addNumber(QFormLayout *form, const QString &label,
                                          Field<double> field, double minimum, double maximum,
                                          double step, const QString &suffix, bool restart)
{
    auto spin = new QDoubleSpinBox(this);
    spin->setRange(minimum, maximum);
    spin->setSingleStep(step);
    spin->setDecimals(step < 1.0 ? 2 : 0);
    spin->setSuffix(suffix);
    spin->setValue(field(m_settings));
    connect(spin, &QDoubleSpinBox::valueChanged, this,
            restart ? &StatCardDialog::replay : &StatCardDialog::changed);
    m_readers << [spin, field](StatCard::Card &c) { field(c) = spin->value(); };
    m_writers << [spin, field](const StatCard::Card &c) {
        spin->setValue(field(const_cast<StatCard::Card &>(c)));
    };
    form->addRow(label, spin);
    return spin;
}

QSpinBox *StatCardDialog::addInteger(QFormLayout *form, const QString &label, Field<int> field,
                                     int minimum, int maximum, const QString &suffix)
{
    auto spin = new QSpinBox(this);
    spin->setRange(minimum, maximum);
    spin->setSuffix(suffix);
    spin->setValue(field(m_settings));
    connect(spin, &QSpinBox::valueChanged, this, &StatCardDialog::changed);
    m_readers << [spin, field](StatCard::Card &c) { field(c) = spin->value(); };
    m_writers << [spin, field](const StatCard::Card &c) {
        spin->setValue(field(const_cast<StatCard::Card &>(c)));
    };
    form->addRow(label, spin);
    return spin;
}

QCheckBox *StatCardDialog::addCheck(QFormLayout *form, const QString &label, Field<bool> field,
                                    bool restart)
{
    auto check = new QCheckBox(label, this);
    check->setChecked(field(m_settings));
    connect(check, &QCheckBox::toggled, this,
            restart ? &StatCardDialog::replay : &StatCardDialog::changed);
    m_readers << [check, field](StatCard::Card &c) { field(c) = check->isChecked(); };
    m_writers << [check, field](const StatCard::Card &c) {
        check->setChecked(field(const_cast<StatCard::Card &>(c)));
    };
    form->addRow(QString(), check);
    return check;
}

QComboBox *StatCardDialog::addChoice(QFormLayout *form, const QString &label,
                                     Field<QString> field,
                                     const QList<QPair<QString, QString>> &choices, bool restart)
{
    auto combo = new QComboBox(this);
    for (const auto &choice : choices)
        combo->addItem(choice.second, choice.first);
    combo->setCurrentIndex(qMax(0, combo->findData(field(m_settings))));
    connect(combo, &QComboBox::currentIndexChanged, this,
            restart ? &StatCardDialog::replay : &StatCardDialog::changed);
    m_readers << [combo, field](StatCard::Card &c) { field(c) = combo->currentData().toString(); };
    m_writers << [combo, field](const StatCard::Card &c) {
        combo->setCurrentIndex(qMax(0, combo->findData(field(const_cast<StatCard::Card &>(c)))));
    };
    form->addRow(label, combo);
    return combo;
}

QPushButton *StatCardDialog::addColor(QFormLayout *form, const QString &label, Field<QColor> field)
{
    auto button = new QPushButton(this);
    button->setFixedSize(64, 22);
    setButtonColor(button, field(m_settings));
    connect(button, &QPushButton::clicked, this, [this, button]() {
        const QColor chosen = QColorDialog::getColor(button->property("color").value<QColor>(),
                                                     this,
                                                     tr("Choose Color"),
                                                     QColorDialog::ShowAlphaChannel);
        if (!chosen.isValid())
            return;
        setButtonColor(button, chosen);
        changed();
    });
    m_readers << [button, field](StatCard::Card &c) {
        field(c) = button->property("color").value<QColor>();
    };
    m_writers << [button, field](const StatCard::Card &c) {
        setButtonColor(button, field(const_cast<StatCard::Card &>(c)));
    };
    form->addRow(label, button);
    return button;
}

void StatCardDialog::addTextStyle(QFormLayout *form,
                                  std::function<StatCard::TextStyle &(StatCard::Card &)> style,
                                  bool withAlign)
{
    using namespace StatCard;
    auto fontBox = new QFontComboBox(this);
    // A list of the fonts installed on this computer, each shown in its own
    // look; a click opens it (an editable box looked like a plain text field).
    fontBox->setEditable(false);
    fontBox->setMaxVisibleItems(20);
    fontBox->setToolTip(tr("Fonts installed on this computer. Type the first letters to jump."));
    fontBox->setCurrentFont(QFont(style(m_settings).font));
    connect(fontBox, &QFontComboBox::currentFontChanged, this, &StatCardDialog::changed);
    m_readers << [fontBox, style](Card &c) { style(c).font = fontBox->currentFont().family(); };
    m_writers << [fontBox, style](const Card &c) {
        fontBox->setCurrentFont(QFont(style(const_cast<Card &>(c)).font));
    };
    form->addRow(tr("Font"), fontBox);
    addNumber(form, tr("Size"), [style](Card &c) -> double & { return style(c).size; }, 20,
              m_settings.kind == "scoreboard" ? 115 : 400,
              5, QStringLiteral(" %"));
    auto weight = new QComboBox(this);
    const QList<QPair<QString, int>> weights{{tr("Light"), 300},
                                             {tr("Regular"), 400},
                                             {tr("Medium"), 500},
                                             {tr("Semibold"), 600},
                                             {tr("Bold"), 700},
                                             {tr("Black"), 900}};
    for (const auto &w : weights)
        weight->addItem(w.first, w.second);
    weight->setCurrentIndex(qMax(0, weight->findData(style(m_settings).weight)));
    connect(weight, &QComboBox::currentIndexChanged, this, &StatCardDialog::changed);
    m_readers << [weight, style](Card &c) { style(c).weight = weight->currentData().toInt(); };
    m_writers << [weight, style](const Card &c) {
        weight->setCurrentIndex(qMax(0, weight->findData(style(const_cast<Card &>(c)).weight)));
    };
    form->addRow(tr("Weight"), weight);
    addCheck(form, tr("Italic"), [style](Card &c) -> bool & { return style(c).italic; });
    addCheck(form, tr("ALL CAPS"), [style](Card &c) -> bool & { return style(c).upper; });
    addNumber(form, tr("Letter spacing"), [style](Card &c) -> double & { return style(c).spacing; },
              -20, 100, 1, QStringLiteral(" %"));
    if (withAlign)
        addChoice(form, tr("Align"), [style](Card &c) -> QString & { return style(c).align; },
                  {{"left", tr("Left")}, {"center", tr("Center")}, {"right", tr("Right")}});
    addColor(form, tr("Color"), [style](Card &c) -> QColor & { return style(c).color; });
    addNumber(form, tr("Outline"), [style](Card &c) -> double & { return style(c).outlineWidth; },
              0, 12, 0.5, tr(" px"));
    addColor(form, tr("Outline color"), [style](Card &c) -> QColor & { return style(c).outline; });
    addCheck(form, tr("Drop shadow"), [style](Card &c) -> bool & { return style(c).shadow; });
    addChoice(form, tr("Effect"), [style](Card &c) -> QString & { return style(c).effect; },
              textEffects(), true);
    addColor(form, tr("Effect color"), [style](Card &c) -> QColor & { return style(c).effectColor; });
}

void StatCardDialog::addAnimation(QFormLayout *form, const QString &label,
                                  std::function<StatCard::Animation &(StatCard::Card &)> animation)
{
    using namespace StatCard;
    addHeading(form, label);
    addChoice(form, tr("Comes in"), [animation](Card &c) -> QString & { return animation(c).type; },
              animationTypes(), true);
    addNumber(form, tr("Delay"), [animation](Card &c) -> double & { return animation(c).delay; },
              0, 10, 0.05, tr(" s"), true);
    addNumber(form, tr("Duration"),
              [animation](Card &c) -> double & { return animation(c).duration; }, 0.05, 5, 0.05,
              tr(" s"), true);
}

QWidget *StatCardDialog::iconField(QLineEdit *edit, bool classBadge)
{
    auto field = new QWidget(this);
    auto layout = new QHBoxLayout(field);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    edit->setPlaceholderText(tr("Emoji (Win+.) or image"));
    edit->setToolTip(tr("Type or paste an emoji, or choose an image file"));
    layout->addWidget(edit, 1);
    if (classBadge) {
        auto badges = new QToolButton(this);
        badges->setText(tr("Badge"));
        badges->setPopupMode(QToolButton::InstantPopup);
        auto menu = new QMenu(badges);
        menu->addAction(tr("Wing"), edit, [edit]() { edit->setText(":wing:"); });
        menu->addAction(tr("Paw"), edit, [edit]() { edit->setText(":paw:"); });
        badges->setMenu(menu);
        layout->addWidget(badges);
    }
    auto browse = new QToolButton(field);
    browse->setText(QStringLiteral("…"));
    browse->setToolTip(tr("Choose an image (PNG, SVG, JPG, WebP)"));
    connect(browse, &QToolButton::clicked, this, [this, edit]() {
        const QString path = QFileDialog::getOpenFileName(this,
                                                          tr("Choose Icon"),
                                                          Settings.openPath(),
                                                          tr("Images (*.png *.svg *.jpg *.jpeg "
                                                             "*.webp *.bmp *.gif)"));
        if (!path.isEmpty())
            edit->setText(QDir::fromNativeSeparators(path));
    });
    layout->addWidget(browse);
    return field;
}

void StatCardDialog::addRow(const StatCard::Row &row)
{
    if (m_rows.size() >= kMaxRows)
        return;
    RowWidgets r;
    r.widget = new QWidget(this);
    auto layout = new QHBoxLayout(r.widget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    r.icon = new QLineEdit(row.icon, r.widget);
    auto icon = iconField(r.icon);
    icon->setFixedWidth(100);
    layout->addWidget(icon);
    r.label = new QLineEdit(row.label, r.widget);
    layout->addWidget(r.label, 1);
    r.from = new QSpinBox(r.widget);
    r.from->setRange(0, 100);
    r.from->setValue(row.from);
    r.from->setToolTip(tr("Where the bar starts, e.g. the value before the change"));
    layout->addWidget(r.from);
    r.arrow = new QLabel(QStringLiteral("→"), r.widget);
    layout->addWidget(r.arrow);
    auto slider = new QSlider(Qt::Horizontal, r.widget);
    slider->setRange(0, 100);
    slider->setFixedWidth(70);
    slider->setValue(row.value);
    layout->addWidget(slider);
    r.value = new QSpinBox(r.widget);
    r.value->setRange(0, 100);
    r.value->setValue(row.value);
    r.value->setToolTip(tr("Where the bar ends"));
    layout->addWidget(r.value);
    connect(slider, &QSlider::valueChanged, r.value, &QSpinBox::setValue);
    connect(r.value, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    // The bar color of this stat: Auto uses the card's bar color.
    r.color = new QPushButton(r.widget);
    r.color->setFixedSize(34, 22);
    r.color->setToolTip(tr("Bar color of this stat. Right-click to use the card's bar color."));
    r.color->setContextMenuPolicy(Qt::CustomContextMenu);
    setButtonColor(r.color, row.color);
    QPushButton *colorButton = r.color;
    connect(r.color, &QPushButton::clicked, this, [this, colorButton]() {
        QColor start = colorButton->property("color").value<QColor>();
        if (!start.isValid())
            start = settings().barFillColor;
        const QColor chosen = QColorDialog::getColor(start, this, tr("Choose Bar Color"),
                                                     QColorDialog::ShowAlphaChannel);
        if (chosen.isValid()) {
            setButtonColor(colorButton, chosen);
            changed();
        }
    });
    connect(r.color, &QWidget::customContextMenuRequested, this, [this, colorButton]() {
        setButtonColor(colorButton, QColor());
        changed();
    });
    layout->addWidget(r.color);
    r.verdict = new QComboBox(r.widget);
    const QList<QPair<QString, int>> verdicts{{tr("▲▲▲ 3 up"), 3},
                                              {tr("▲▲ 2 up"), 2},
                                              {tr("▲ 1 up"), 1},
                                              {tr("● Same"), 0},
                                              {tr("▼ 1 down"), -1},
                                              {tr("▼▼ 2 down"), -2},
                                              {tr("▼▼▼ 3 down"), -3},
                                              {tr("None"), StatCard::NoVerdict}};
    for (const auto &v : verdicts)
        r.verdict->addItem(v.first, v.second);
    r.verdict->setCurrentIndex(qMax(0, r.verdict->findData(row.verdict)));
    layout->addWidget(r.verdict);
    r.highlight = new QToolButton(r.widget);
    r.highlight->setText(QStringLiteral("★"));
    r.highlight->setCheckable(true);
    r.highlight->setChecked(row.highlight);
    r.highlight->setToolTip(tr("Key stat: the bar flashes and keeps glowing once it is full"));
    layout->addWidget(r.highlight);
    connect(r.highlight, &QToolButton::toggled, this, &StatCardDialog::replay);
    // Comparison cards: the other sides' values.
    for (QSpinBox **spin : {&r.valueB, &r.valueC}) {
        *spin = new QSpinBox(r.widget);
        (*spin)->setRange(0, 100);
        (*spin)->setValue(spin == &r.valueB ? row.valueB : row.valueC);
        (*spin)->setToolTip(spin == &r.valueB ? tr("Value of side 2") : tr("Value of side 3"));
        connect(*spin, &QSpinBox::valueChanged, this, &StatCardDialog::replay);
        layout->insertWidget(layout->indexOf(r.color), *spin);
    }
    auto up = new QToolButton(r.widget);
    up->setText(QStringLiteral("↑"));
    up->setToolTip(tr("Move this stat up"));
    connect(up, &QToolButton::clicked, this, [this, widget = r.widget]() { moveRowUp(widget); });
    layout->addWidget(up);
    auto remove = new QToolButton(r.widget);
    remove->setText(QStringLiteral("✕"));
    remove->setToolTip(tr("Remove this stat"));
    QWidget *widget = r.widget;
    connect(remove, &QToolButton::clicked, this, [this, widget]() { removeRow(widget); });
    layout->addWidget(remove);
    connect(r.icon, &QLineEdit::textChanged, this, &StatCardDialog::changed);
    connect(r.label, &QLineEdit::textChanged, this, &StatCardDialog::changed);
    connect(r.value, &QSpinBox::valueChanged, this, &StatCardDialog::replay);
    connect(r.from, &QSpinBox::valueChanged, this, &StatCardDialog::replay);
    connect(r.verdict, &QComboBox::currentIndexChanged, this, &StatCardDialog::changed);
    m_rowsLayout->addWidget(r.widget);
    m_rows << r;
    updateRowButtons();
    updateRowKind();
}

// A comparison row shows a value per side; a stat row a from -> value pair,
// a color, a badge and the key stat star.
void StatCardDialog::updateRowKind()
{
    const bool versus = m_settings.kind == "versus";
    const bool third = versus && m_thirdSide && !m_thirdSide->text().trimmed().isEmpty();
    for (auto &r : m_rows) {
        r.from->setVisible(!versus);
        r.arrow->setVisible(!versus);
        r.verdict->setVisible(!versus);
        r.highlight->setVisible(!versus);
        r.color->setVisible(!versus);
        r.valueB->setVisible(versus);
        r.valueC->setVisible(third);
        r.value->setToolTip(versus ? tr("Value of side 1") : tr("Where the bar ends"));
    }
}

void StatCardDialog::moveRowUp(QWidget *widget)
{
    for (int i = 1; i < m_rows.size(); ++i) {
        if (m_rows.at(i).widget == widget) {
            m_rows.swapItemsAt(i, i - 1);
            m_rowsLayout->removeWidget(widget);
            m_rowsLayout->insertWidget(i - 1, widget);
            replay();
            return;
        }
    }
}

void StatCardDialog::removeRow(QWidget *widget)
{
    if (m_rows.size() <= 1)
        return;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).widget == widget) {
            m_rows.removeAt(i);
            widget->deleteLater();
            break;
        }
    }
    updateRowButtons();
    changed();
}

void StatCardDialog::updateRowButtons()
{
    if (m_addRow)
        m_addRow->setEnabled(m_rows.size() < kMaxRows);
}

StatCard::Card StatCardDialog::settings() const
{
    StatCard::Card s = m_settings;
    for (const auto &reader : m_readers)
        reader(s);
    s.rows.clear();
    for (const auto &r : m_rows)
        s.rows << StatCard::Row{r.icon->text().trimmed(),
                                r.label->text(),
                                r.value->value(),
                                r.verdict->currentData().toInt(),
                                r.from->value(),
                                r.color->property("color").value<QColor>(),
                                r.highlight->isChecked(),
                                r.valueB->value(),
                                r.valueC->value()};
    return s;
}

void StatCardDialog::changed()
{
    if (m_timer && !m_timer->isActive())
        showFrame();
}

void StatCardDialog::replay()
{
    if (!m_timer)
        return;
    m_demoPoint = false;
    m_clock.restart();
    m_timer->start();
}

void StatCardDialog::showFrame()
{
    if (!m_preview)
        return;
    StatCard::Card s = settings();
    double seconds = m_clock.isValid() ? m_clock.elapsed() / 1000.0 : 100.0;
    const double end = StatCard::animationSeconds(s);
    if (s.kind == "scoreboard") {
        // Do not let a replay show a *future* score when the cursor is a
        // fraction of a second before a kill. Only animate the selected point.
        const auto current = s.scoreAt(m_scoreTime);
        const auto previous = m_scoreTime > 0 ? s.scoreAt(m_scoreTime - 1) : current;
        s.scores.clear();
        if (m_demoPoint && seconds < s.scoreSeconds + 0.55) {
            s.setScore(0, current);
            s.setScore(1, {current.first == 999 ? 998 : current.first + 1, current.second});
        } else {
            m_demoPoint = false;
            s.setScore(0, previous);
            s.setScore(1, current);
        }
        if (seconds >= s.scoreSeconds && !m_demoPoint)
            m_timer->stop();
        seconds = 0.000001 + qMin(seconds, s.scoreSeconds);
    } else if (StatCard::needsFullLength(s)) {
        // Plays the whole clip, exit included, then starts over.
        seconds = std::fmod(seconds, qMax(0.5, s.durationSeconds + 0.6));
    } else if (seconds > end + 0.5) {
        m_timer->stop();
    }
    const qreal dpr = devicePixelRatioF();
    const bool detail = s.kind == "scoreboard" && m_detailPreview;
    const QSize canvas = detail ? m_previewFrame * 4 : m_previewFrame;
    const QRect crop = detail ? StatCard::panelRect(s, canvas).toAlignedRect().adjusted(-16, -16, 16, 16)
                              : QRect(QPoint(), canvas);
    QImage frame(crop.size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(QColor("#1d1f24"));
    {
        QPainter p(&frame);
        // A checkerboard shows where the card is see-through.
        for (int y = 0; y < frame.height(); y += 24)
            for (int x = (y / 24) % 2 * 24; x < frame.width(); x += 48)
                p.fillRect(x, y, 24, 24, QColor("#24272d"));
        p.translate(-crop.topLeft());
        StatCard::paint(p, s, canvas, seconds);
    }
    const QSize box = m_preview->size() - QSize(4, 4);
    QPixmap pixmap = QPixmap::fromImage(
        frame.scaled(box * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    pixmap.setDevicePixelRatio(dpr);
    m_preview->setPixmap(pixmap);
}

namespace StatCardClip {

const char *kProperty = "pattistudio:statcard";

bool isCard(Mlt::Producer &producer)
{
    return producer.is_valid() && producer.get(kProperty);
}

bool readSettings(Mlt::Producer &producer, StatCard::Card *settings)
{
    if (!isCard(producer))
        return false;
    const auto doc = QJsonDocument::fromJson(QByteArray(producer.get(kProperty)));
    if (!doc.isObject())
        return false;
    *settings = StatCard::Card::fromJson(doc.object());
    return true;
}

static QSize frameSize()
{
    return QSize(MLT.profile().width(), MLT.profile().height());
}

int frameRepeat(double fps)
{
    // Bars and waves look smooth at 25-30 drawn frames a second; at 50 or 60
    // the clip shows each drawn frame twice: half the files to render, store
    // and decode while it plays.
    return fps > 31.0 ? qMax(1, qRound(fps / 30.0)) : 1;
}

// The longest a card clip can be made on the timeline (without an exit
// animation, which has to end with the clip).
static constexpr double kMaxSeconds = 180.0;

// The frame files of a card and which drawn frame each one shows. The
// entrance is drawn once; after it the idle loop (kLoopSeconds) repeats as
// hard links to the frames already drawn, so a longer clip costs no drawing
// and almost no disk space.
struct FramePlan
{
    int files{1};
    QVector<int> source; // source[i] == i: draw it, else link to that frame
};

static FramePlan framePlan(const StatCard::Card &settings, double fps)
{
    const double drawnFps = fps / frameRepeat(fps);
    const bool exit = settings.exitAnim.type != "none";
    const double seconds = exit ? settings.durationSeconds
                                : qMax(settings.durationSeconds, kMaxSeconds);
    FramePlan plan;
    plan.files = qMax(1, qCeil(seconds * drawnFps));
    plan.source.resize(plan.files);
    const int loopStart = qCeil(StatCard::loopStartSeconds(settings) * drawnFps);
    const int loop = qRound(StatCard::loopSeconds(settings) * drawnFps);
    const double exitStart = settings.durationSeconds - settings.exitAnim.delay
                             - settings.exitAnim.duration - 0.1;
    for (int i = 0; i < plan.files; ++i) {
        int source = i;
        if (exit && i / drawnFps >= exitStart)
            source = i; // the exit is drawn frame by frame
        else if (loop <= 0 && i > loopStart)
            source = loopStart; // nothing moves any more
        else if (loop > 0 && i >= loopStart + loop)
            source = loopStart + (i - loopStart) % loop;
        plan.source[i] = source;
    }
    return plan;
}

static QString framePath(const QDir &dir, int i)
{
    return dir.filePath(QStringLiteral("frame_%1.png").arg(i, 4, 10, QChar('0')));
}

// A hard link where the disk supports it, a copy otherwise.
static bool linkFrame(const QString &from, const QString &to, bool &linksWork)
{
    if (linksWork) {
        std::error_code error;
        std::filesystem::create_hard_link(std::filesystem::path(from.toStdU16String()),
                                          std::filesystem::path(to.toStdU16String()),
                                          error);
        if (!error)
            return true;
        LOG_WARNING() << "stat card: no hard links here, copying frames:"
                      << QString::fromStdString(error.message());
        linksWork = false;
    }
    return QFile::copy(from, to);
}

static int framesRendered(const QString &folder)
{
    const QDir dir(folder);
    QFile done(dir.filePath("done"));
    if (!done.open(QIODevice::ReadOnly))
        return 0;
    const int files = done.readAll().trimmed().toInt();
    // Check the endpoints without opening thousands of idle-loop links.
    if (files <= 0 || QFileInfo(framePath(dir, 0)).size() <= 0
        || QFileInfo(framePath(dir, files - 1)).size() <= 0)
        return 0;
    return files;
}

// Patti'studio: the mask is independent of the animation. Repair it on its
// own when the PNG has disappeared, even if the frame cache still has "done".
static bool writeMask(const StatCard::Card &settings, const QSize &size, const QDir &dir)
{
    const QString path = dir.filePath("mask.png");
    if (!StatCard::saveMask(settings, size, path)) {
        LOG_ERROR() << "stat card: cannot save mask" << path;
        return false;
    }
    return true;
}

static QString cacheRoot()
{
    return QDir(Settings.appDataLocation()).filePath(QStringLiteral("statcards"));
}

static QString folderFor(const StatCard::Card &settings, const QSize &frame, double fps)
{
    QByteArray key = QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact);
    key += QByteArray::number(frame.width()) + 'x' + QByteArray::number(frame.height());
    key += '@' + QByteArray::number(fps, 'f', 3);
    key += "/loop1"; // renders before the idle loop started over after 5 s
    const QString hash = QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex().left(16);
    return QDir(cacheRoot()).filePath(hash);
}

// Renders made more than 60 days ago and not used since go away; a project
// that still uses one renders it again when it opens (see fixResource()).
static void removeOldRenders()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    const QDateTime limit = QDateTime::currentDateTime().addDays(-60);
    QDir root(cacheRoot());
    for (const auto &info : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QFileInfo marker(QDir(info.filePath()).filePath("done"));
        if (!marker.exists() || marker.lastModified() < limit) {
            LOG_INFO() << "stat card: removing old render" << info.fileName();
            QDir(info.filePath()).removeRecursively();
        }
    }
}

static void touch(const QString &path)
{
    QFile file(path);
    if (file.open(QIODevice::ReadWrite))
        file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
}

QString render(const StatCard::Card &settings, QWidget *parent)
{
    return render(settings, frameSize(), MLT.profile().fps(), parent);
}

QString render(const StatCard::Card &settings, const QSize &size, double fps, QWidget *parent)
{
    if (size.isEmpty() || fps <= 0.0)
        return {};
    removeOldRenders();
    const QString folder = folderFor(settings, size, fps);
    QDir dir(folder);
    if (framesRendered(folder) > 0) {
        if (QFileInfo(dir.filePath("mask.png")).size() <= 0 && !writeMask(settings, size, dir))
            return {};
        touch(dir.filePath("done"));
        return folder; // rendered before
    }
    if (!dir.mkpath(".")) {
        LOG_ERROR() << "stat card: cannot create" << folder;
        return {};
    }
    const FramePlan plan = framePlan(settings, fps);
    QVector<int> draw;
    for (int i = 0; i < plan.files; ++i)
        if (plan.source.at(i) == i)
            draw << i;
    const int frames = draw.size();
    const double drawnFps = fps / frameRepeat(fps);
    QProgressDialog progress(QObject::tr("Rendering the stat card..."),
                             QObject::tr("Cancel"),
                             0,
                             frames + 1,
                             parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    // Frames are independent: render them on all cores but one.
    std::atomic<int> written{0};
    std::atomic<bool> failed{false};
    std::atomic<bool> cancelled{false};
    QThreadPool pool;
    pool.setMaxThreadCount(qMax(1, QThread::idealThreadCount() - 1));
    for (int i : draw) {
        pool.start([&, i]() {
            if (cancelled || failed)
                return;
            const QImage image = StatCard::renderFrame(settings, size, i / drawnFps);
            QImageWriter writer(framePath(dir, i));
            writer.setQuality(85); // light compression: fast to write and to read
            if (!writer.write(image)) {
                LOG_ERROR() << "stat card: cannot write frame" << i << writer.errorString();
                failed = true;
            }
            ++written;
        });
    }
    while (!pool.waitForDone(40)) {
        progress.setValue(written);
        if (progress.wasCanceled())
            cancelled = true;
    }
    if (cancelled || failed)
        return {};
    // The rest of the clip: links to the idle loop.
    bool linksWork = true;
    int files = plan.files;
    const int copyLimit = qCeil(settings.durationSeconds * drawnFps) + 1;
    for (int i = 0; i < plan.files; ++i) {
        const int source = plan.source.at(i);
        if (source == i)
            continue;
        if (!linksWork && i >= copyLimit) {
            files = i; // copies would fill the disk: the clip ends here
            break;
        }
        const QString to = framePath(dir, i);
        QFile::remove(to);
        if (!linkFrame(framePath(dir, source), to, linksWork)) {
            LOG_ERROR() << "stat card: cannot write frame" << i;
            return {};
        }
    }
    if (!writeMask(settings, size, dir))
        return {};
    QSaveFile done(dir.filePath("done"));
    const QByteArray count = QByteArray::number(files);
    if (!done.open(QIODevice::WriteOnly) || done.write(count) != count.size() || !done.commit()) {
        LOG_ERROR() << "stat card: cannot complete render" << folder << done.errorString();
        return {};
    }
    progress.setValue(frames + 1);
    LOG_INFO() << "stat card rendered" << frames << "frames," << files << "files to" << folder;
    return folder;
}

static QString sequencePath(const QString &folder)
{
    return QDir::fromNativeSeparators(folder) + "/frame_%04d.png";
}

static QString boardPath(const StatCard::Card &s, const QSize &size, double fps, bool mask)
{
    const QString root = QDir(Settings.appDataLocation()).filePath("scoreboards");
    const auto path = StatCard::scoreboardResource(s, size, fps, root);
    if (!mask || path.isEmpty())
        return path;
    const QDir folder = QFileInfo(path).absoluteDir();
    const QString png = folder.filePath("mask.png");
    if (QFileInfo(png).size() <= 0 && !writeMask(s, size, folder))
        return {};
    return png;
}

QString producerXml(const StatCard::Card &settings, int frames, QWidget *parent, int sourceIn)
{
    if (settings.kind == "scoreboard") {
        const auto path = boardPath(settings, frameSize(), MLT.profile().fps(), false);
        if (path.isEmpty())
            return {};
        // The internal playlist uses the project's own profile. The regular
        // XML producer supports random seeks across transparent PNG sequences.
        Mlt::Producer clip(MLT.profile(), "xml", path.toUtf8().constData());
        if (!clip.is_valid() || clip.get_length() < sourceIn + frames)
            return {};
        clip.set(kShotcutVirtualClip, 1);
        clip.set(kShotcutCaptionProperty, "Scoreboard");
        clip.set(kProperty, QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact).constData());
        clip.set_in_and_out(sourceIn, sourceIn + frames - 1);
        return MLT.XML(&clip);
    }
    const QString folder = render(settings, parent);
    if (folder.isEmpty())
        return {};
    const QString resource = sequencePath(folder);
    Mlt::Producer producer(MLT.profile(), "qimage", resource.toUtf8().constData());
    if (!producer.is_valid()) {
        LOG_ERROR() << "stat card: qimage cannot open" << resource;
        return {};
    }
    // The clip can be made as long as there are frame files: past them an
    // image sequence would start over.
    const int repeat = frameRepeat(MLT.profile().fps());
    const int files = framesRendered(folder);
    const int length = qMax(1, (files > 0 ? files : 1) * repeat);
    producer.set("ttl", repeat);
    producer.set(kShotcutSequenceProperty, 1);
    producer.set("length", producer.frames_to_time(length, mlt_time_clock));
    producer.set_in_and_out(0, qBound(0, frames - 1, length - 1));
    producer.set(kShotcutCaptionProperty,
                 settings.title.isEmpty() ? QObject::tr("Stat Card").toUtf8().constData()
                                          : QObject::tr("Stat Card: %1")
                                                .arg(settings.title)
                                                .toUtf8()
                                                .constData());
    producer.set(kProperty,
                 QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact).constData());
    return MLT.XML(&producer);
}

QString maskPath(const StatCard::Card &settings, QWidget *parent)
{
    if (settings.kind == "scoreboard")
        return boardPath(settings, frameSize(), MLT.profile().fps(), true);
    const QString folder = render(settings, parent);
    return folder.isEmpty() ? QString() : QDir(folder).filePath("mask.png");
}

bool fixResource(const QString &settingsJson, const QSize &frame, double fps, bool mask,
                 QString &resource)
{
    const auto doc = QJsonDocument::fromJson(settingsJson.toUtf8());
    if (!doc.isObject() || frame.isEmpty() || fps <= 0.0)
        return false;
    const StatCard::Card settings = StatCard::Card::fromJson(doc.object());
    if (settings.kind == "scoreboard") {
        const auto path = boardPath(settings, frame, fps, mask);
        if (path.isEmpty() || QDir::fromNativeSeparators(resource) == path)
            return false;
        resource = path;
        return true;
    }
    const QString folder = folderFor(settings, frame, fps);
    const QString expected = mask ? QDir::fromNativeSeparators(QDir(folder).filePath("mask.png"))
                                  : sequencePath(folder);
    const bool rendered = framesRendered(folder) > 0 && (!mask || QFileInfo(expected).size() > 0);
    if (rendered && QDir::fromNativeSeparators(resource) == expected) {
        touch(QDir(folder).filePath("done"));
        return false;
    }
    // Frames from another computer or a removed render: draw them here.
    if (!rendered && render(settings, frame, fps, nullptr).isEmpty())
        return false;
    LOG_INFO() << "stat card: resource" << resource << "->" << expected;
    resource = expected;
    return true;
}

} // namespace StatCardClip
