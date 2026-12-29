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
#include "docks/playlistdock.h"
#include "docks/timelinedock.h"
#include <QUndoStack>
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "shotcut_mlt_properties.h"

#include <QUuid>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QProgressDialog>
#include <QTimer>

#include <MltProducer.h>

#include <memory>

// Patti'studio: apply the finished matte to its source clip.
namespace CharacterCutout {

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
    if (!info || !info->producer || !clip.is_valid()) {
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
    // Patti'studio: the worker reads the original video, never the smaller proxy.
    if (!video.is_valid()) {
        emit timeline->showStatusMessage(QObject::tr("Could not read %1").arg(resource));
        return;
    }
    const int width = video.get_int("meta.media.width"), height = video.get_int("meta.media.height");
    if (width <= 0 || height <= 0) {
        emit timeline->showStatusMessage(QObject::tr("Could not read %1").arg(resource));
        return;
    }
    // Frames are counted in the video's own rate, as Pattimage reads them.
    const double fps = MLT.profile().fps();
    const double rateNum = video.get_double("meta.media.frame_rate_num");
    const double rateDen = video.get_double("meta.media.frame_rate_den");
    const double videoFps = rateNum > 0 && rateDen > 0 ? rateNum / rateDen : fps;
    const int videoFrames = qMax(1, qRound(info->frame_count / fps * videoFps));
    auto frameAt = [&](int n) {
        // The video is opened in the project profile: map the video frame
        // to a profile frame from the clip's in-point.
        return MLT.image(video, info->frame_in + qRound(n / videoFps * fps), width, height);
    };
    CharacterBoxDialog dialog(frameAt, videoFrames, videoFps, &MAIN);
    dialog.enablePreview(exe, resource, info->frame_in / fps);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const bool saveToCuts = dialog.saveToCuts();
    const QRect box = dialog.box();
    const double startSeconds = info->frame_in / fps;
    const double seconds = info->frame_count / fps;
    const QFileInfo source(resource);
    const QString out = source.dir().filePath(
        QStringLiteral("%1 cutout %2-%3.mov").arg(source.completeBaseName()).arg(info->frame_in)
            .arg(QUuid::createUuid().toString(QUuid::Id128).left(10)));
    const QString progressFile = out + QStringLiteral(".progress");

    auto process = new QProcess(&MAIN);
    configureWorker(process, exe);
    process->setArguments(QStringList{"--cut-out-job",
                           resource,
                           dialog.boxesArgument(),
                           QString::number(startSeconds, 'f', 4),
                           QString::number(seconds, 'f', 4),
                           out} + dialog.options());

    auto progress = new QProgressDialog(QObject::tr("Cutting out the character…"),
                                        QObject::tr("Cancel"), 0, 100, &MAIN);
    progress->setWindowTitle(QObject::tr("Cut Out Moving Character"));
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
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
            if (progress->value() == progress->maximum())
                progress->setLabelText(QObject::tr("Packing transparent video..."));
        }
    };
    QObject::connect(poll, &QTimer::timeout, progress, readProgress);
    const auto cancelFile = out + ".cancel";
    QObject::connect(progress, &QProgressDialog::canceled, process, [process, cancelFile, poll] {
        poll->stop();
        QFile marker(cancelFile);
        if (!marker.open(QIODevice::WriteOnly)) {
            process->kill();
            return;
        }
        QTimer::singleShot(15000, process, [process] { process->kill(); });
    });
    const auto sourceId = MLT.ensureHasUuid(*info->producer);
    const int sourceIn = info->frame_in;
    const int length = info->frame_count;
    QPointer<TimelineDock> dock(timeline);
    QObject::connect(process,
                     &QProcess::finished,
                     &MAIN,
                     [=](int code, QProcess::ExitStatus status) {
                         poll->stop();
                         const bool cancelled = progress->wasCanceled() || QFileInfo::exists(cancelFile);
                         if (!cancelled)
                             readProgress();
                         QFile::remove(cancelFile);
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
                         // Patti'studio: follow a moved clip but never paste onto an unrelated edit.
                         int track = -1, index = -1;
                         const auto current = dock->model()->tractor()
                             ? dock->model()->findClipByUuid(sourceId, track, index) : nullptr;
                         QString activePath;
                         if (current && current->producer) {
                             auto &p = *current->producer;
                             activePath = QString::fromUtf8(p.get(kOriginalResourceProperty));
                             if (activePath.isEmpty())
                                 activePath = QString::fromUtf8(p.get("resource"));
                         }
                         if (!current || QFileInfo(activePath) != QFileInfo(resource)
                             || current->frame_in != sourceIn || current->frame_count != length
                             || (!saveToCuts && dock->isTrackLocked(track))) {
                             QMessageBox::information(&MAIN, QObject::tr("Cut Out Moving Character"),
                                 QObject::tr("The source changed or is locked. Your cut-out is saved at %1.").arg(path));
                             return;
                         }
                         // Patti'studio: keep the transparent take for later reuse.
                         if (saveToCuts) {
                             const int last = qMin(length, cutout.get_length()) - 1;
                             cutout.set(kShotcutBinsProperty, "Saved Cuts");
                             cutout.set(kShotcutCaptionProperty, QFileInfo(path).fileName().toUtf8().constData());
                             MLT.setUuid(cutout, QUuid::createUuid());
                             bool saved = false;
                             if (last >= 0 && !cutout.set_in_and_out(0, last)) {
                                 const auto xml = MLT.XML(&cutout);
                                 if (!xml.isEmpty()) {
                                     auto stack = MAIN.undoStack();
                                     stack->beginMacro(QObject::tr("Save character cut-out"));
                                     saved = MAIN.playlistDock()->appendSavedCuts(
                                         {{xml, 0, last, cutout.filter_count()}});
                                     stack->endMacro();
                                     if (!saved)
                                         stack->undo();
                                 }
                             }
                             if (saved)
                                 emit dock->showStatusMessage(QObject::tr("Character saved to Media > Saved Cuts."));
                             else
                                 QMessageBox::information(&MAIN, QObject::tr("Cut Out Moving Character"),
                                     QObject::tr("Could not add to Saved Cuts. Your file is at %1.").arg(path));
                             return;
                         }
                         dock->setSelection({QPoint(index, track)});
                         int placed = -1;
                         if (dock->addOverlayAt(MLT.XML(&cutout), current->start, length, &placed))
                             emit dock->showStatusMessage(
                                 QObject::tr("The character without its background is on the track "
                                             "above the clip: %1")
                                     .arg(QFileInfo(path).fileName()));
                         else
                             QMessageBox::information(&MAIN, QObject::tr("Cut Out Moving Character"),
                                 QObject::tr("Could not add the overlay. Your cut-out is saved at %1.").arg(path));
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
