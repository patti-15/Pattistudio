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
#include <QFontComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageWriter>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <atomic>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>

static const int kMaxRows = 8;
StatCardDialog::StatCardDialog(const StatCard::Card &settings, bool editing, QWidget *parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(editing ? tr("Edit Stat Card") : tr("Stat Card"));
    setMinimumSize(1260, 700);
    // The preview has the project's shape (16:9, 9:16, 1:1...).
    m_previewFrame = QSize(MLT.profile().width(), MLT.profile().height());
    if (m_previewFrame.isEmpty())
        m_previewFrame = QSize(1920, 1080);
    m_previewFrame.scale(960, 960, Qt::KeepAspectRatio);
    auto mainLayout = new QHBoxLayout(this);

    // Settings on the left, in a scroll area.
    auto scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setMinimumWidth(680);
    auto form = new QWidget(scroll);
    auto formLayout = new QVBoxLayout(form);
    scroll->setWidget(form);
    mainLayout->addWidget(scroll, 0);

    auto cardBox = new QGroupBox(tr("Card"), form);
    auto cardForm = new QFormLayout(cardBox);
    m_title = new QLineEdit(settings.title, cardBox);
    cardForm->addRow(tr("Title"), m_title);
    m_headerIcon = new QLineEdit(settings.headerIcon, cardBox);
    cardForm->addRow(tr("Title icon"), iconField(m_headerIcon));
    m_font = new QFontComboBox(cardBox);
    m_font->setCurrentFont(QFont(settings.fontFamily));
    cardForm->addRow(tr("Font"), m_font);
    m_position = new QComboBox(cardBox);
    m_position->addItem(tr("Center"), "center");
    m_position->addItem(tr("Left"), "left");
    m_position->addItem(tr("Right"), "right");
    m_position->setCurrentIndex(qMax(0, m_position->findData(settings.position)));
    cardForm->addRow(tr("Position"), m_position);
    m_scale = new QSpinBox(cardBox);
    m_scale->setRange(30, 200);
    m_scale->setSuffix(" %");
    m_scale->setValue(qRound(settings.scale * 100));
    cardForm->addRow(tr("Size"), m_scale);
    m_radius = new QSpinBox(cardBox);
    m_radius->setRange(0, 60);
    m_radius->setValue(settings.radius);
    cardForm->addRow(tr("Corner radius"), m_radius);
    m_duration = new QDoubleSpinBox(cardBox);
    m_duration->setRange(1.0, 60.0);
    m_duration->setSingleStep(0.5);
    m_duration->setSuffix(tr(" s"));
    m_duration->setValue(settings.durationSeconds);
    if (editing) {
        m_duration->setEnabled(false);
        m_duration->setToolTip(tr("Trim the clip on the timeline to change its length."));
    }
    cardForm->addRow(tr("Length"), m_duration);
    formLayout->addWidget(cardBox);

    auto rowsBox = new QGroupBox(tr("Stats"), form);
    auto rowsBoxLayout = new QVBoxLayout(rowsBox);
    auto header = new QLabel(tr("Icon (emoji or image)  ·  Name  ·  From → Value (0-100)  ·  "
                                "Bar color  ·  Badge"),
                             rowsBox);
    header->setStyleSheet("color: #9a9aa4;");
    rowsBoxLayout->addWidget(header);
    m_rowsLayout = new QVBoxLayout;
    m_rowsLayout->setSpacing(4);
    rowsBoxLayout->addLayout(m_rowsLayout);
    m_addRow = new QPushButton(tr("Add stat"), rowsBox);
    connect(m_addRow, &QPushButton::clicked, this, [this]() {
        addRow({QStringLiteral("⭐"), tr("New stat"), 50, 1, 0, QColor()});
        changed();
    });
    rowsBoxLayout->addWidget(m_addRow, 0, Qt::AlignLeft);
    formLayout->addWidget(rowsBox);

    auto barsBox = new QGroupBox(tr("Bars"), form);
    auto barsForm = new QFormLayout(barsBox);
    m_effect = new QComboBox(barsBox);
    for (const auto &effect : StatCard::barEffects())
        m_effect->addItem(StatCard::barEffectName(effect), effect);
    m_effect->setCurrentIndex(qMax(0, m_effect->findData(settings.barEffect)));
    barsForm->addRow(tr("Effect"), m_effect);
    m_fillSeconds = new QDoubleSpinBox(barsBox);
    m_fillSeconds->setRange(0.0, 10.0);
    m_fillSeconds->setSingleStep(0.1);
    m_fillSeconds->setSuffix(tr(" s"));
    m_fillSeconds->setValue(settings.fillSeconds);
    barsForm->addRow(tr("Fill time"), m_fillSeconds);
    m_stagger = new QDoubleSpinBox(barsBox);
    m_stagger->setRange(0.0, 3.0);
    m_stagger->setSingleStep(0.05);
    m_stagger->setSuffix(tr(" s"));
    m_stagger->setValue(settings.staggerSeconds);
    barsForm->addRow(tr("Delay between bars"), m_stagger);
    m_bounce = new QCheckBox(tr("Spring past the value and settle"), barsBox);
    m_bounce->setChecked(settings.bounce);
    barsForm->addRow(QString(), m_bounce);
    m_ticks = new QCheckBox(tr("Show tick marks"), barsBox);
    m_ticks->setChecked(settings.ticks);
    barsForm->addRow(QString(), m_ticks);
    m_showValue = new QCheckBox(tr("Show the number"), barsBox);
    m_showValue->setChecked(settings.showValue);
    barsForm->addRow(QString(), m_showValue);
    formLayout->addWidget(barsBox);

    auto colorsBox = new QGroupBox(tr("Colors"), form);
    auto colorsForm = new QFormLayout(colorsBox);
    const QList<QPair<QString, QColor StatCard::Card::*>> colors{
        {tr("Panel"), &StatCard::Card::panelColor},
        {tr("Borders"), &StatCard::Card::borderColor},
        {tr("Title box"), &StatCard::Card::titleBoxColor},
        {tr("Title text"), &StatCard::Card::titleColor},
        {tr("Icon boxes"), &StatCard::Card::iconBoxColor},
        {tr("Text"), &StatCard::Card::textColor},
        {tr("Bar background"), &StatCard::Card::barTrackColor},
        {tr("Bar fill"), &StatCard::Card::barFillColor},
        {tr("Up arrows"), &StatCard::Card::upColor},
        {tr("Down arrows"), &StatCard::Card::downColor}};
    for (const auto &entry : colors) {
        auto button = colorButton(settings.*(entry.second));
        colorsForm->addRow(entry.first, button);
        m_colors << qMakePair(button, entry.second);
    }
    formLayout->addWidget(colorsBox);

    auto resetButton = new QPushButton(tr("Reset to the gray template"), form);
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        const auto defaults = StatCard::Card::defaults();
        for (auto &pair : m_colors) {
            const QColor color = defaults.*(pair.second);
            pair.first->setProperty("color", color);
            pair.first->setStyleSheet(QStringLiteral("background: %1; border: 1px solid #555;")
                                          .arg(color.name(QColor::HexArgb)));
        }
        m_effect->setCurrentIndex(m_effect->findData(defaults.barEffect));
        changed();
    });
    formLayout->addWidget(resetButton, 0, Qt::AlignLeft);
    formLayout->addStretch(1);

    // Preview and buttons on the right.
    auto right = new QVBoxLayout;
    m_preview = new QLabel(this);
    m_preview->setMinimumSize(m_previewFrame / 1.8);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setStyleSheet("background: #101014; border: 1px solid #303036;");
    right->addWidget(m_preview, 1);
    auto hint = new QLabel(tr("Tip: put a video on the track above the card and Alt+click that "
                              "track's header: the video becomes the card's background."),
                           this);
    hint->setWordWrap(true);
    hint->setStyleSheet("color: #9a9aa4;");
    right->addWidget(hint);
    auto replayButton = new QPushButton(tr("Replay animation"), this);
    connect(replayButton, &QPushButton::clicked, this, &StatCardDialog::replay);
    right->addWidget(replayButton, 0, Qt::AlignLeft);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Apply"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    right->addWidget(buttons);
    mainLayout->addLayout(right, 1);

    for (const auto &row : settings.rows)
        addRow(row);
    updateRowButtons();

    for (auto edit : {m_title, m_headerIcon})
        connect(edit, &QLineEdit::textChanged, this, &StatCardDialog::changed);
    connect(m_font, &QFontComboBox::currentFontChanged, this, &StatCardDialog::changed);
    for (auto combo : {m_position, m_effect})
        connect(combo, &QComboBox::currentIndexChanged, this, &StatCardDialog::changed);
    for (auto spin : {m_scale, m_radius})
        connect(spin, &QSpinBox::valueChanged, this, &StatCardDialog::changed);
    for (auto spin : {m_duration, m_fillSeconds, m_stagger})
        connect(spin, &QDoubleSpinBox::valueChanged, this, &StatCardDialog::replay);
    for (auto check : {m_ticks, m_showValue})
        connect(check, &QCheckBox::toggled, this, &StatCardDialog::changed);
    connect(m_bounce, &QCheckBox::toggled, this, &StatCardDialog::replay);
    connect(m_effect, &QComboBox::currentIndexChanged, this, &StatCardDialog::replay);

    m_timer = new QTimer(this);
    m_timer->setInterval(33);
    connect(m_timer, &QTimer::timeout, this, &StatCardDialog::showFrame);
    replay();
}

QWidget *StatCardDialog::iconField(QLineEdit *edit)
{
    auto field = new QWidget(this);
    auto layout = new QHBoxLayout(field);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    edit->setPlaceholderText(tr("Emoji (Win+.) or image"));
    edit->setToolTip(tr("Type or paste an emoji, or choose an image file"));
    layout->addWidget(edit, 1);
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

QPushButton *StatCardDialog::colorButton(const QColor &color)
{
    auto button = new QPushButton(this);
    button->setFixedSize(64, 22);
    button->setProperty("color", color);
    button->setStyleSheet(
        QStringLiteral("background: %1; border: 1px solid #555;").arg(color.name(QColor::HexArgb)));
    connect(button, &QPushButton::clicked, this, [this, button]() {
        const QColor chosen = QColorDialog::getColor(button->property("color").value<QColor>(),
                                                     this,
                                                     tr("Choose Color"),
                                                     QColorDialog::ShowAlphaChannel);
        if (!chosen.isValid())
            return;
        button->setProperty("color", chosen);
        button->setStyleSheet(QStringLiteral("background: %1; border: 1px solid #555;")
                                  .arg(chosen.name(QColor::HexArgb)));
        changed();
    });
    return button;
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
    icon->setFixedWidth(110);
    layout->addWidget(icon);
    r.label = new QLineEdit(row.label, r.widget);
    layout->addWidget(r.label, 1);
    auto slider = new QSlider(Qt::Horizontal, r.widget);
    slider->setRange(0, 100);
    slider->setFixedWidth(80);
    slider->setValue(row.value);
    layout->addWidget(slider);
    r.from = new QSpinBox(r.widget);
    r.from->setRange(0, 100);
    r.from->setValue(row.from);
    r.from->setToolTip(tr("Where the bar starts, e.g. the value before the change"));
    layout->addWidget(r.from);
    layout->addWidget(new QLabel(QStringLiteral("→"), r.widget));
    r.value = new QSpinBox(r.widget);
    r.value->setRange(0, 100);
    r.value->setValue(row.value);
    r.value->setToolTip(tr("Where the bar ends"));
    layout->addWidget(r.value);
    connect(slider, &QSlider::valueChanged, r.value, &QSpinBox::setValue);
    connect(r.value, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    // The bar color of this stat: empty uses the card's bar color.
    r.color = new QPushButton(r.widget);
    r.color->setFixedSize(30, 22);
    r.color->setToolTip(tr("Bar color of this stat. Right-click to use the card's bar color."));
    r.color->setContextMenuPolicy(Qt::CustomContextMenu);
    auto showColor = [](QPushButton *button, const QColor &color) {
        button->setProperty("color", color);
        button->setText(color.isValid() ? QString() : tr("Auto"));
        button->setStyleSheet(color.isValid()
                                  ? QStringLiteral("background: %1; border: 1px solid #555;")
                                        .arg(color.name(QColor::HexArgb))
                                  : QStringLiteral("font-size: 9px;"));
    };
    showColor(r.color, row.color);
    QPushButton *colorButton = r.color;
    connect(r.color, &QPushButton::clicked, this, [this, colorButton, showColor]() {
        QColor start = colorButton->property("color").value<QColor>();
        if (!start.isValid())
            start = settings().barFillColor;
        const QColor chosen = QColorDialog::getColor(start, this, tr("Choose Bar Color"),
                                                     QColorDialog::ShowAlphaChannel);
        if (chosen.isValid()) {
            showColor(colorButton, chosen);
            changed();
        }
    });
    connect(r.color, &QWidget::customContextMenuRequested, this, [this, colorButton, showColor]() {
        showColor(colorButton, QColor());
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
    s.title = m_title->text();
    s.headerIcon = m_headerIcon->text().trimmed();
    s.fontFamily = m_font->currentFont().family();
    s.position = m_position->currentData().toString();
    s.scale = m_scale->value() / 100.0;
    s.radius = m_radius->value();
    s.durationSeconds = m_duration->value();
    s.barEffect = m_effect->currentData().toString();
    s.ticks = m_ticks->isChecked();
    s.bounce = m_bounce->isChecked();
    s.showValue = m_showValue->isChecked();
    s.fillSeconds = m_fillSeconds->value();
    s.staggerSeconds = m_stagger->value();
    for (const auto &pair : m_colors)
        s.*(pair.second) = pair.first->property("color").value<QColor>();
    s.rows.clear();
    for (const auto &r : m_rows)
        s.rows << StatCard::Row{r.icon->text().trimmed(),
                                r.label->text(),
                                r.value->value(),
                                r.verdict->currentData().toInt(),
                                r.from->value(),
                                r.color->property("color").value<QColor>()};
    return s;
}

void StatCardDialog::changed()
{
    if (!m_timer->isActive())
        showFrame();
}

void StatCardDialog::replay()
{
    m_clock.restart();
    m_timer->start();
}

void StatCardDialog::showFrame()
{
    const StatCard::Card s = settings();
    double seconds = m_clock.isValid() ? m_clock.elapsed() / 1000.0 : 100.0;
    const double end = StatCard::animationSeconds(s);
    // Effects that keep moving keep the preview running.
    if (seconds > end + 0.5 && !StatCard::isAnimatedAfterFill(s))
        m_timer->stop();
    const qreal dpr = devicePixelRatioF();
    QImage frame(m_previewFrame, QImage::Format_ARGB32_Premultiplied);
    frame.fill(QColor("#1d1f24"));
    {
        QPainter p(&frame);
        // A checkerboard shows where the card is see-through.
        for (int y = 0; y < frame.height(); y += 24)
            for (int x = (y / 24) % 2 * 24; x < frame.width(); x += 48)
                p.fillRect(x, y, 24, 24, QColor("#24272d"));
        StatCard::paint(p, s, m_previewFrame, seconds);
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

static int frameCount(const StatCard::Card &settings, double fps)
{
    const double drawnFps = fps / frameRepeat(fps);
    const double seconds = StatCard::isAnimatedAfterFill(settings)
                               ? settings.durationSeconds
                               : qMin(settings.durationSeconds, StatCard::animationSeconds(settings));
    return qMax(1, qCeil(seconds * drawnFps) + 1);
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
    if (QFile::exists(dir.filePath("done"))) {
        touch(dir.filePath("done"));
        return folder; // rendered before
    }
    if (!dir.mkpath(".")) {
        LOG_ERROR() << "stat card: cannot create" << folder;
        return {};
    }
    const int frames = frameCount(settings, fps);
    const double drawnFps = fps / frameRepeat(fps);
    QProgressDialog progress(QObject::tr("Rendering the stat card..."),
                             QObject::tr("Cancel"),
                             0,
                             frames,
                             parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    // Frames are independent: render them on all cores but one.
    std::atomic<int> written{0};
    std::atomic<bool> failed{false};
    std::atomic<bool> cancelled{false};
    QThreadPool pool;
    pool.setMaxThreadCount(qMax(1, QThread::idealThreadCount() - 1));
    for (int i = 0; i < frames; ++i) {
        pool.start([&, i]() {
            if (cancelled || failed)
                return;
            const QImage image = StatCard::renderFrame(settings, size, i / drawnFps);
            QImageWriter writer(
                dir.filePath(QStringLiteral("frame_%1.png").arg(i, 4, 10, QChar('0'))));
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
    StatCard::renderMask(settings, size).save(dir.filePath("mask.png"));
    QFile done(dir.filePath("done"));
    done.open(QIODevice::WriteOnly);
    progress.setValue(frames);
    LOG_INFO() << "stat card rendered" << frames << "frames to" << folder;
    return folder;
}

static QString sequencePath(const QString &folder)
{
    return QDir::fromNativeSeparators(folder) + "/frame_%04d.png";
}

QString producerXml(const StatCard::Card &settings, int frames, QWidget *parent)
{
    const QString folder = render(settings, parent);
    if (folder.isEmpty())
        return {};
    const QString resource = sequencePath(folder);
    Mlt::Producer producer(MLT.profile(), "qimage", resource.toUtf8().constData());
    if (!producer.is_valid()) {
        LOG_ERROR() << "stat card: qimage cannot open" << resource;
        return {};
    }
    // The last frame holds for as long as the clip is made.
    const int length = qMax(frames, qRound(MLT.profile().fps() * 4 * 3600));
    producer.set("ttl", frameRepeat(MLT.profile().fps()));
    producer.set(kShotcutSequenceProperty, 1);
    producer.set("length", producer.frames_to_time(length, mlt_time_clock));
    producer.set_in_and_out(0, qMax(0, frames - 1));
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
    const QString folder = folderFor(settings, frame, fps);
    const QString expected = mask ? QDir::fromNativeSeparators(QDir(folder).filePath("mask.png"))
                                  : sequencePath(folder);
    const bool rendered = QFile::exists(QDir(folder).filePath("done"));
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
