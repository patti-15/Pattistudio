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

#include "charactercutout.h"

#include "Logger.h"
#include "docks/timelinedock.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "shotcut_mlt_properties.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <MltProducer.h>

#include <memory>

// The picture of a frame; drag to draw the box round the character. The box
// that applies here (drawn on an earlier frame) shows dashed.
class CharacterBoxDialog::Picture : public QWidget
{
public:
    explicit Picture(const QImage &frame, QWidget *parent)
        : QWidget(parent)
        , m_frame(frame)
    {
        QSize size = frame.size();
        size.scale(860, 520, Qt::KeepAspectRatio);
        setFixedSize(size);
        setCursor(Qt::CrossCursor);
    }
    void setFrame(const QImage &frame)
    {
        if (!frame.isNull())
            m_frame = frame;
        update();
    }
    QSize frameSize() const { return m_frame.size(); }
    QRect box;      // drawn on this frame
    QRect earlier;  // drawn on an earlier frame (still followed here)
    std::function<void(const QRect &)> drawn;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(rect(), m_frame);
        if (box.isEmpty() && !earlier.isEmpty()) {
            p.setPen(QPen(QColor(255, 255, 255, 200), 1, Qt::DashLine));
            p.drawRect(toWidget(earlier));
        }
        if (box.isEmpty())
            return;
        const QRect shown = toWidget(box);
        QPainterPath dim;
        dim.addRect(rect());
        dim.addRect(shown);
        p.fillPath(dim, QColor(0, 0, 0, 120));
        p.setPen(QPen(QColor("#20c76a"), 2));
        p.drawRect(shown);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_start = toFrame(e->position().toPoint());
        box = QRect();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton))
            return;
        box = QRect(m_start, toFrame(e->position().toPoint())).normalized() & m_frame.rect();
        update();
    }
    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (drawn)
            drawn(box);
    }

private:
    double scale() const { return double(width()) / qMax(1, m_frame.width()); }
    QPoint toFrame(const QPoint &p) const { return (QPointF(p) / scale()).toPoint(); }
    QRect toWidget(const QRect &r) const
    {
        return QRectF(QPointF(r.topLeft()) * scale(), QSizeF(r.size()) * scale()).toRect();
    }
    QImage m_frame;
    QPoint m_start;
};

CharacterBoxDialog::CharacterBoxDialog(const QImage &frame, QWidget *parent)
    : CharacterBoxDialog([frame](int) { return frame; }, 1, 30.0, parent)
{}

CharacterBoxDialog::CharacterBoxDialog(std::function<QImage(int)> frameAt,
                                       int frameCount,
                                       double fps,
                                       QWidget *parent)
    : QDialog(parent)
    , m_frameAt(std::move(frameAt))
    , m_frameCount(qMax(1, frameCount))
    , m_fps(fps > 0 ? fps : 30.0)
{
    setWindowTitle(tr("Cut Out Moving Character"));
    auto layout = new QVBoxLayout(this);
    auto hint = new QLabel(
        tr("1. Draw a box round the character, with a little room for weapons and spells.\n"
           "2. Play through with the slider. If the box slides onto someone else in a fight, "
           "go to that frame and draw the box again: the cut-out starts following from there.\n"
           "The result goes on the track above the clip."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    m_picture = new Picture(m_frameAt(0), this);
    m_picture->drawn = [this](const QRect &box) { onBoxDrawn(box); };
    layout->addWidget(m_picture, 0, Qt::AlignHCenter);

    auto row = new QHBoxLayout;
    m_slider = new QSlider(Qt::Horizontal);
    m_slider->setRange(0, m_frameCount - 1);
    m_slider->setSingleStep(1);
    m_slider->setPageStep(qMax(1, qRound(m_fps)));
    m_slider->setTracking(false); // fetch a frame when the handle is let go
    m_slider->setVisible(m_frameCount > 1);
    connect(m_slider, &QSlider::valueChanged, this, &CharacterBoxDialog::showFrame);
    connect(m_slider, &QSlider::sliderMoved, this, [this](int frame) {
        m_position->setText(tr("%1 s").arg(frame / m_fps, 0, 'f', 2));
    });
    row->addWidget(m_slider, 1);
    m_position = new QLabel;
    m_position->setVisible(m_frameCount > 1);
    row->addWidget(m_position);
    m_clear = new QPushButton(tr("Remove Box Here"));
    m_clear->setToolTip(tr("Remove the box drawn on this frame"));
    m_clear->setVisible(m_frameCount > 1);
    connect(m_clear, &QPushButton::clicked, this, [this] {
        if (m_frame == 0)
            return; // the first frame always needs a box: draw a new one
        m_boxes.remove(m_frame);
        showFrame(m_frame);
    });
    row->addWidget(m_clear);
    layout->addLayout(row);

    m_info = new QLabel;
    m_info->setWordWrap(true);
    layout->addWidget(m_info);

    auto form = new QFormLayout;
    m_aura = new QComboBox;
    m_aura->addItems(CharacterCutout::auras());
    form->addRow(tr("Aura"), m_aura);
    layout->addLayout(form);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Cut Out"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (box().width() < 8 || box().height() < 8) {
            QMessageBox::information(this,
                                     windowTitle(),
                                     tr("Draw a box round the character on the first frame."));
            m_slider->setValue(0);
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    showFrame(0);
}

void CharacterBoxDialog::showFrame(int frame)
{
    m_frame = qBound(0, frame, m_frameCount - 1);
    if (m_frameCount > 1)
        m_picture->setFrame(m_frameAt(m_frame));
    m_picture->box = m_boxes.value(m_frame);
    m_picture->earlier = QRect();
    for (auto it = m_boxes.constBegin(); it != m_boxes.constEnd() && it.key() < m_frame; ++it)
        m_picture->earlier = it.value();
    m_picture->update();
    m_position->setText(tr("%1 s").arg(m_frame / m_fps, 0, 'f', 2));
    m_clear->setEnabled(m_frame > 0 && m_boxes.contains(m_frame));
    updateInfo();
}

void CharacterBoxDialog::onBoxDrawn(const QRect &box)
{
    if (box.width() < 8 || box.height() < 8)
        m_boxes.remove(m_frame);
    else
        m_boxes.insert(m_frame, box);
    showFrame(m_frame);
}

void CharacterBoxDialog::updateInfo()
{
    const double seconds = m_frameCount / m_fps;
    // Measured: about 5 frames a second for a 1080p60 game recording on a
    // 4-core machine; the time grows with the frame count, not the box.
    const QSize size = m_picture->frameSize();
    const double pixels = qMax(1, size.width() * size.height());
    const double perSecond = qBound(2.0, 5.0 * (1920.0 * 1080.0) / pixels, 30.0);
    const int minutes = qMax(1, qRound(m_frameCount / perSecond / 60.0));
    QString text = tr("Clip: %1 s (%2 frames). The cut-out takes about %3 min on this computer.")
                       .arg(seconds, 0, 'f', 1)
                       .arg(m_frameCount)
                       .arg(minutes);
    if (m_boxes.size() > 1)
        text += ' ' + tr("Boxes on %1 frames.").arg(m_boxes.size());
    if (seconds > 15)
        text += ' ' + tr("Tip: shorter clips (under 15 s) are quicker and stay on the character "
                         "more easily. Split the clip first.");
    m_info->setText(text);
}

QRect CharacterBoxDialog::box() const
{
    return m_boxes.value(0);
}

void CharacterBoxDialog::setBox(const QRect &box)
{
    m_boxes.insert(0, box);
    showFrame(m_frame);
}

QString CharacterBoxDialog::boxesArgument() const
{
    QStringList parts;
    for (auto it = m_boxes.constBegin(); it != m_boxes.constEnd(); ++it) {
        const QRect &b = it.value();
        parts << QStringLiteral("%1:%2,%3,%4,%5")
                     .arg(it.key())
                     .arg(b.x())
                     .arg(b.y())
                     .arg(b.width())
                     .arg(b.height());
    }
    return parts.join(';');
}

QString CharacterBoxDialog::aura() const
{
    return m_aura->currentText();
}

namespace CharacterCutout {

QStringList auras()
{
    // Keep in step with AURAS in apps/pattimage/video_cutout.py.
    return {"None",
            "Electric Blue",
            "Empatti Green",
            "Death Knight Purple",
            "Legendary Gold",
            "Fire",
            "Blue Fire",
            "Green Fire",
            "Purple Fire"};
}

static QString pattimageExe()
{
    const QDir dir(QCoreApplication::applicationDirPath() + "/../PattiCreative");
    const QString exe = dir.absoluteFilePath(QStringLiteral("Pattimage.exe"));
    return QFileInfo(exe).isFile() ? exe : QString();
}

void start(TimelineDock *timeline, int trackIndex, int clipIndex)
{
    auto info = timeline->model()->getClipInfo(trackIndex, clipIndex);
    auto clip = timeline->producerForClip(trackIndex, clipIndex);
    if (!info || !clip.is_valid()) {
        emit timeline->showStatusMessage(QObject::tr("Select one video clip first."));
        return;
    }
    Mlt::Producer parent(clip.is_cut() ? clip.parent() : clip);
    QString resource = QString::fromUtf8(parent.get(kOriginalResourceProperty)); // not a proxy
    if (resource.isEmpty())
        resource = QString::fromUtf8(parent.get("resource"));
    const QString service = QString::fromLatin1(parent.get("mlt_service"));
    if (!service.startsWith(QLatin1String("avformat")) || !QFileInfo(resource).isFile()) {
        emit timeline->showStatusMessage(
            QObject::tr("Cut Out Moving Character works on a video clip from a file."));
        return;
    }
    const QString exe = pattimageExe();
    if (exe.isEmpty()) {
        emit timeline->showStatusMessage(
            QObject::tr("Cut Out Moving Character needs Pattimage, which is installed with "
                        "Patti'studio. Reinstall Patti'studio to add it."));
        return;
    }

    // The clip's first frame at the video's own size: the box is in its pixels.
    Mlt::Producer video(MLT.profile(), "avformat", resource.toUtf8().constData());
    const int width = parent.get_int("meta.media.width"), height = parent.get_int("meta.media.height");
    if (!video.is_valid() || width <= 0 || height <= 0) {
        emit timeline->showStatusMessage(QObject::tr("Could not read %1").arg(resource));
        return;
    }
    // Frames are counted in the video's own rate, as Pattimage reads them.
    const double fps = MLT.profile().fps();
    const double rateNum = parent.get_double("meta.media.frame_rate_num");
    const double rateDen = parent.get_double("meta.media.frame_rate_den");
    const double videoFps = rateNum > 0 && rateDen > 0 ? rateNum / rateDen : fps;
    const int videoFrames = qMax(1, qRound(info->frame_count / fps * videoFps));
    auto frameAt = [&](int n) {
        // The video is opened in the project profile: map the video frame
        // to a profile frame from the clip's in-point.
        return MLT.image(video, info->frame_in + qRound(n / videoFps * fps), width, height);
    };
    CharacterBoxDialog dialog(frameAt, videoFrames, videoFps, &MAIN);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const QRect box = dialog.box();
    const double startSeconds = info->frame_in / fps;
    const double seconds = info->frame_count / fps;
    const QFileInfo source(resource);
    const QString out = source.dir().filePath(
        QStringLiteral("%1 cutout %2.mov").arg(source.completeBaseName()).arg(info->frame_in));
    const QString progressFile = out + QStringLiteral(".progress");
    QFile::remove(progressFile);

    auto process = new QProcess(&MAIN);
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto key : {"QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QML2_IMPORT_PATH",
                           "QML_IMPORT_PATH", "PYTHONHOME", "PYTHONPATH"})
        env.remove(key);
    env.insert("PYINSTALLER_RESET_ENVIRONMENT", "1");
    process->setProcessEnvironment(env);
    process->setWorkingDirectory(QFileInfo(exe).absolutePath());
    process->setProgram(exe);
    process->setArguments({"--cut-out-job",
                           resource,
                           dialog.boxesArgument(),
                           QString::number(startSeconds, 'f', 4),
                           QString::number(seconds, 'f', 4),
                           out,
                           dialog.aura()});

    auto progress = new QProgressDialog(QObject::tr("Cutting out the character…"),
                                        QObject::tr("Cancel"), 0, 100, &MAIN);
    progress->setWindowTitle(QObject::tr("Cut Out Moving Character"));
    progress->setMinimumDuration(0);
    progress->setValue(0);
    auto poll = new QTimer(progress);
    auto lastLine = std::make_shared<QString>();
    auto readProgress = [=]() {
        QFile file(progressFile);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return;
        const auto lines = QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
        if (lines.isEmpty())
            return;
        *lastLine = lines.last().trimmed();
        const auto parts = lastLine->split(' ');
        if (parts.size() == 3 && parts[0] == QLatin1String("progress")) {
            progress->setMaximum(qMax(1, parts[2].toInt()));
            progress->setValue(qMin(parts[1].toInt(), progress->maximum()));
        }
    };
    QObject::connect(poll, &QTimer::timeout, progress, readProgress);
    QObject::connect(progress, &QProgressDialog::canceled, process, [process] { process->kill(); });
    const int position = info->start;
    const int length = info->frame_count;
    QPointer<TimelineDock> dock(timeline);
    QObject::connect(process,
                     &QProcess::finished,
                     &MAIN,
                     [=](int code, QProcess::ExitStatus status) {
                         readProgress();
                         const bool cancelled = progress->wasCanceled();
                         progress->deleteLater();
                         process->deleteLater();
                         QFile::remove(progressFile);
                         if (cancelled)
                             return;
                         if (status != QProcess::NormalExit || code != 0
                             || !lastLine->startsWith(QLatin1String("done "))) {
                             QString why = lastLine->startsWith(QLatin1String("error "))
                                               ? lastLine->mid(6)
                                               : QObject::tr("Pattimage stopped (code %1).").arg(code);
                             LOG_WARNING() << "character cut-out failed" << why;
                             QMessageBox::warning(&MAIN,
                                                  QObject::tr("Cut Out Moving Character"),
                                                  QObject::tr("The cut-out failed: %1").arg(why));
                             return;
                         }
                         const QString path = lastLine->mid(5).trimmed();
                         Mlt::Producer cutout(MLT.profile(), path.toUtf8().constData());
                         if (!dock || !cutout.is_valid()) {
                             QMessageBox::warning(&MAIN,
                                                  QObject::tr("Cut Out Moving Character"),
                                                  QObject::tr("Could not open %1").arg(path));
                             return;
                         }
                         dock->setSelection({QPoint(clipIndex, trackIndex)});
                         int placed = -1;
                         if (dock->addOverlayAt(MLT.XML(&cutout), position, length, &placed))
                             emit dock->showStatusMessage(
                                 QObject::tr("The character without its background is on the track "
                                             "above the clip: %1")
                                     .arg(QFileInfo(path).fileName()));
                     });
    LOG_INFO() << "character cut-out" << resource << box << startSeconds << seconds;
    process->start();
    if (!process->waitForStarted(10000)) {
        progress->deleteLater();
        process->deleteLater();
        QMessageBox::warning(&MAIN,
                             QObject::tr("Cut Out Moving Character"),
                             QObject::tr("Could not start Pattimage."));
        return;
    }
    poll->start(300);
}

} // namespace CharacterCutout
