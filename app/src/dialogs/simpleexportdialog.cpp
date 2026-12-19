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

#include "simpleexportdialog.h"

#include "mainwindow.h"
#include "mltcontroller.h"
#include "settings.h"
#include "util.h"

#include <MltProperties.h>
#include <QtWidgets>

namespace {
// Short side of the picture for each resolution choice.
const int kShortSides[] = {480, 720, 1080, 1440, 2160};
const char *kResolutionNames[] = {"480p", "720p", "1080p", "2K", "4K"};
// Typical bitrate in Mbit/s for "Recommended" at 30 fps, by resolution; only
// used to estimate the file size.
const double kMbps[] = {2.5, 5.0, 10.0, 18.0, 35.0};

struct Codec
{
    const char *label;
    const char *vcodec;
    bool hardware;
    double sizeFactor;
};
const Codec kCodecs[] = {
    {QT_TRANSLATE_NOOP("SimpleExportDialog", "H.264"), "libx264", false, 1.0},
    {QT_TRANSLATE_NOOP("SimpleExportDialog", "H.265 (HEVC)"), "libx265", false, 0.6},
    {QT_TRANSLATE_NOOP("SimpleExportDialog", "H.264 (NVIDIA graphics card)"), "h264_nvenc", true, 1.0},
    {QT_TRANSLATE_NOOP("SimpleExportDialog", "H.265 (NVIDIA graphics card)"), "hevc_nvenc", true, 0.6},
};
} // namespace

static QLabel *sectionLabel(const QString &text)
{
    auto label = new QLabel(text);
    label->setStyleSheet("font-weight: bold; padding: 6px 0 2px 0; border-bottom: 1px solid #3a3a40;");
    return label;
}

SimpleExportDialog::SimpleExportDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Export"));
    setModal(true);
    setMinimumWidth(720);

    // Preview of the current frame.
    auto preview = new QLabel;
    preview->setFixedSize(320, 180);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet("background: #0d0d0f; border-radius: 6px;");
    if (MLT.producer() && MLT.producer()->is_valid()) {
        const double dar = MLT.profile().dar() > 0 ? MLT.profile().dar() : 16.0 / 9.0;
        QSize size = dar >= 16.0 / 9.0 ? QSize(320, qRound(320 / dar))
                                       : QSize(qRound(180 * dar), 180);
        size = QSize(size.width() & ~1, size.height() & ~1);
        // A copy of the timeline, so the player's own producer is not moved.
        Mlt::Producer copy(MLT.profile(), "xml-string", MLT.XML().toUtf8().constData());
        QImage image;
        if (copy.is_valid())
            image = MLT.image(copy, MLT.producer()->position(), size.width(), size.height());
        if (!image.isNull())
            preview->setPixmap(QPixmap::fromImage(image));
    }

    m_name = new QLineEdit;
    const QString project = QFileInfo(MAIN.fileName()).completeBaseName();
    m_name->setText(project.isEmpty() ? tr("Untitled") : project);
    m_folder = new QLineEdit(Settings.encodePath());
    auto browseButton = new QToolButton;
    browseButton->setIcon(QIcon::fromTheme("document-open"));
    browseButton->setToolTip(tr("Choose the folder"));
    connect(browseButton, &QToolButton::clicked, this, &SimpleExportDialog::browse);
    auto folderRow = new QHBoxLayout;
    folderRow->setContentsMargins(0, 0, 0, 0);
    folderRow->addWidget(m_folder, 1);
    folderRow->addWidget(browseButton);

    const int profileShort = qMin(MLT.profile().width(), MLT.profile().height());
    m_resolution = new QComboBox;
    int resIndex = 2;
    for (int i = 0; i < 5; ++i) {
        m_resolution->addItem(QString::fromLatin1(kResolutionNames[i]));
        if (kShortSides[i] == profileShort)
            resIndex = i;
    }
    m_resolution->setCurrentIndex(resIndex);

    m_quality = new QComboBox;
    m_quality->addItem(tr("Lower (smaller file)"));
    m_quality->addItem(tr("Recommended"));
    m_quality->addItem(tr("Higher (larger file)"));
    m_quality->setCurrentIndex(1);

    m_codec = new QComboBox;
    for (const auto &c : kCodecs)
        m_codec->addItem(tr(c.label));

    m_format = new QComboBox;
    m_format->addItem("MP4", "mp4");
    m_format->addItem("MOV", "mov");

    m_fps = new QComboBox;
    const double profileFps = MLT.profile().fps();
    int fpsIndex = -1;
    for (double f : {24.0, 25.0, 30.0, 50.0, 60.0}) {
        m_fps->addItem(QStringLiteral("%1 fps").arg(f), f);
        if (qAbs(f - profileFps) < 0.01)
            fpsIndex = m_fps->count() - 1;
    }
    if (fpsIndex < 0) {
        m_fps->addItem(QStringLiteral("%1 fps").arg(profileFps, 0, 'f', 3), profileFps);
        fpsIndex = m_fps->count() - 1;
    }
    m_fps->setCurrentIndex(fpsIndex);

    m_audio = new QCheckBox(tr("Export audio (AAC 320 kb/s)"));
    m_audio->setChecked(true);

    // Patti'studio: one-click upload presets. Changing any setting by hand
    // switches back to Custom.
    m_preset = new QComboBox;
    m_preset->addItem(tr("Custom"));
    m_preset->addItem(tr("YouTube 1080p 60 fps"));
    m_preset->addItem(tr("YouTube 1080p 60 fps (NVIDIA, fast)"));
    m_preset->addItem(tr("YouTube 1440p 60 fps (sharper on YouTube)"));
    m_preset->setItemData(3,
                          tr("YouTube streams 1440p uploads at a higher quality, even when "
                             "watched at 1080p. Good for pixel-art games."),
                          Qt::ToolTipRole);

    auto form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft);
    form->setHorizontalSpacing(16);
    form->addRow(tr("Name"), m_name);
    form->addRow(tr("Export to"), folderRow);
    form->addRow(tr("Preset"), m_preset);
    form->addRow(sectionLabel(tr("Video")));
    form->addRow(tr("Resolution"), m_resolution);
    form->addRow(tr("Quality"), m_quality);
    form->addRow(tr("Codec"), m_codec);
    form->addRow(tr("Format"), m_format);
    form->addRow(tr("Frame rate"), m_fps);
    form->addRow(sectionLabel(tr("Audio")));
    form->addRow(QString(), m_audio);

    auto top = new QHBoxLayout;
    top->addWidget(preview, 0, Qt::AlignTop);
    top->addSpacing(16);
    top->addLayout(form, 1);

    m_estimate = new QLabel;
    m_estimate->setStyleSheet("color: #b8b8c0;");
    auto exportButton = new QPushButton(tr("Export"));
    exportButton->setDefault(true);
    exportButton->setObjectName("pattistudioPrimaryButton");
    exportButton->setStyleSheet("QPushButton#pattistudioPrimaryButton { background: #c8102e;"
                                " color: white; border: 1px solid #e01f3d; border-radius: 6px;"
                                " padding: 6px 22px; font-weight: bold; }"
                                " QPushButton#pattistudioPrimaryButton:hover { background: #e01f3d; }");
    auto advancedButton = new QPushButton(tr("Advanced..."));
    advancedButton->setToolTip(tr("Open the full export panel with every setting"));
    auto cancelButton = new QPushButton(tr("Cancel"));
    connect(exportButton, &QPushButton::clicked, this, [this]() {
        if (m_name->text().trimmed().isEmpty() || !QDir(m_folder->text()).exists()) {
            QMessageBox::warning(this, windowTitle(), tr("Enter a name and an existing folder."));
            return;
        }
        if (QFileInfo::exists(fileName())
            && QMessageBox::question(this,
                                     windowTitle(),
                                     tr("%1 already exists. Replace it?")
                                         .arg(QDir::toNativeSeparators(fileName())))
                   != QMessageBox::Yes)
            return;
        accept();
    });
    connect(advancedButton, &QPushButton::clicked, this, [this]() {
        m_advanced = true;
        reject();
    });
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    auto bottom = new QHBoxLayout;
    bottom->addWidget(m_estimate, 1);
    bottom->addWidget(exportButton);
    bottom->addWidget(advancedButton);
    bottom->addWidget(cancelButton);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->addLayout(top, 1);
    auto line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setStyleSheet("color: #3a3a40;");
    layout->addWidget(line);
    layout->addLayout(bottom);

    for (auto combo : {m_resolution, m_quality, m_codec, m_fps, m_format}) {
        connect(combo, &QComboBox::currentIndexChanged, this, &SimpleExportDialog::updateEstimate);
        connect(combo, &QComboBox::currentIndexChanged, this, [this]() {
            if (!m_applyingPreset)
                m_preset->setCurrentIndex(0);
        });
    }
    connect(m_preset, &QComboBox::currentIndexChanged, this, &SimpleExportDialog::applyPreset);
    connect(m_audio, &QCheckBox::toggled, this, &SimpleExportDialog::updateEstimate);
    updateEstimate();
}

void SimpleExportDialog::applyPreset(int index)
{
    if (index <= 0)
        return;
    m_applyingPreset = true;
    // Resolution: 2 = 1080p, 3 = 1440p (see kShortSides).
    m_resolution->setCurrentIndex(index == 3 ? 3 : 2);
    m_quality->setCurrentIndex(1);
    m_codec->setCurrentIndex(index == 2 ? 2 : 0); // H.264, or H.264 NVIDIA
    m_format->setCurrentIndex(m_format->findData("mp4"));
    const int fps60 = m_fps->findData(60.0);
    if (fps60 >= 0)
        m_fps->setCurrentIndex(fps60);
    m_audio->setChecked(true);
    m_applyingPreset = false;
    updateEstimate();
}

QSize SimpleExportDialog::outputSize() const
{
    const int shortSide = kShortSides[qBound(0, m_resolution->currentIndex(), 4)];
    const int pw = qMax(1, MLT.profile().width());
    const int ph = qMax(1, MLT.profile().height());
    const double dar = MLT.profile().dar() > 0 ? MLT.profile().dar() : double(pw) / ph;
    int w, h;
    if (dar >= 1.0) {
        h = shortSide;
        w = qRound(shortSide * dar);
    } else {
        w = shortSide;
        h = qRound(shortSide / dar);
    }
    return QSize(w + (w & 1), h + (h & 1)); // encoders need even sizes
}

QString SimpleExportDialog::fileName() const
{
    QString name = m_name->text().trimmed();
    static const QRegularExpression invalid(QStringLiteral("[<>:\"/\\\\|?*]"));
    name.replace(invalid, "_");
    const QString ext = m_format->currentData().toString();
    if (!name.endsWith('.' + ext, Qt::CaseInsensitive))
        name += '.' + ext;
    return QDir(m_folder->text()).filePath(name);
}

QString SimpleExportDialog::videoCodec() const
{
    return QString::fromLatin1(kCodecs[qBound(0, m_codec->currentIndex(), 3)].vcodec);
}

bool SimpleExportDialog::isHardwareCodec() const
{
    return kCodecs[qBound(0, m_codec->currentIndex(), 3)].hardware;
}

void SimpleExportDialog::fillPreset(Mlt::Properties &preset) const
{
    const QSize size = outputSize();
    const QString vcodec = videoCodec();
    const int q = m_quality->currentIndex(); // 0 lower, 1 recommended, 2 higher
    preset.set("f", m_format->currentData().toString().toLatin1().constData());
    preset.set("movflags", "+faststart");
    preset.set("vcodec", vcodec.toLatin1().constData());
    preset.set("width", size.width());
    preset.set("height", size.height());
    preset.set("r", m_fps->currentData().toDouble());
    preset.set("progressive", 1);
    if (vcodec == "libx264") {
        static const int crf[] = {23, 18, 14};
        preset.set("vprofile", "high");
        preset.set("preset", "medium");
        preset.set("crf", crf[q]);
        preset.set("bf", 2);
    } else if (vcodec == "libx265") {
        static const int crf[] = {28, 23, 19};
        preset.set("preset", "medium");
        preset.set("crf", crf[q]);
    } else {
        static const int cq[] = {25, 19, 15};
        preset.set("cq", cq[q]);
        if (vcodec == "h264_nvenc")
            preset.set("bf", 2);
    }
    if (m_audio->isChecked()) {
        preset.set("acodec", "aac");
        preset.set("ar", 48000);
        preset.set("ab", "320k");
    } else {
        preset.set("an", 1);
    }
    preset.set("meta.preset.extension", m_format->currentData().toString().toLatin1().constData());
}

void SimpleExportDialog::updateEstimate()
{
    double seconds = 0;
    if (MLT.producer() && MLT.producer()->is_valid() && MLT.profile().fps() > 0)
        seconds = MLT.producer()->get_length() / MLT.profile().fps();
    static const double qualityFactor[] = {0.6, 1.0, 1.8};
    double mbps = kMbps[qBound(0, m_resolution->currentIndex(), 4)]
                  * qualityFactor[qBound(0, m_quality->currentIndex(), 2)]
                  * kCodecs[qBound(0, m_codec->currentIndex(), 3)].sizeFactor;
    if (m_fps->currentData().toDouble() > 31)
        mbps *= 1.5;
    if (m_audio->isChecked())
        mbps += 0.32;
    const double megabytes = mbps * seconds / 8.0;
    const QTime t = QTime(0, 0).addMSecs(qRound64(seconds * 1000));
    const QString duration = seconds >= 3600 ? t.toString("h:mm:ss") : t.toString("m:ss");
    const QString size = megabytes >= 1000 ? tr("%1 GB").arg(megabytes / 1000.0, 0, 'f', 1)
                                           : tr("%1 MB").arg(qMax(1.0, megabytes), 0, 'f', 0);
    const QSize out = outputSize();
    m_estimate->setText(tr("Duration: %1  |  %2 x %3  |  Size: about %4")
                            .arg(duration)
                            .arg(out.width())
                            .arg(out.height())
                            .arg(size));
}

void SimpleExportDialog::browse()
{
    const QString dir = QFileDialog::getExistingDirectory(this,
                                                          tr("Export to"),
                                                          m_folder->text(),
                                                          Util::getFileDialogOptions()
                                                              | QFileDialog::ShowDirsOnly);
    if (!dir.isEmpty())
        m_folder->setText(QDir::toNativeSeparators(dir));
}
