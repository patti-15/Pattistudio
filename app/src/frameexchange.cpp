// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: exchange PNGs without sharing live project state.
#include "mainwindow.h"

#include "docks/playlistdock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "jobs/meltjob.h"
#include "mltcontroller.h"
#include "proxymanager.h"
#include "shotcut_mlt_properties.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QImageReader>
#include <QMimeData>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QUuid>
#include <QXmlStreamReader>
#include <memory>

namespace {
QString exchangeFolder(const QString &part)
{
    const auto root = qEnvironmentVariable("LOCALAPPDATA", QDir::homePath() + "/AppData/Local");
    const auto path = QDir(root).filePath("PattiCreative/Exchange/" + part);
    return QDir().mkpath(path) ? path : QString();
}

// ProxyManager normally falls back to the current resource if the original
// property is absent. A still for design work must never use that fallback.
bool originalsAvailable(const QString &xml)
{
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement() || (reader.name() != QStringLiteral("chain")
                                         && reader.name() != QStringLiteral("producer")))
            continue;
        bool proxy = false;
        QString original;
        while (reader.readNextStartElement()) {
            const auto key = reader.attributes().value("name");
            if (reader.name() == QStringLiteral("property") && key == QLatin1String(kIsProxyProperty)) {
                proxy = true;
                reader.skipCurrentElement();
            } else if (reader.name() == QStringLiteral("property")
                       && key == QLatin1String(kOriginalResourceProperty)) {
                original = reader.readElementText();
            } else {
                reader.skipCurrentElement();
            }
        }
        if (proxy && (!QFileInfo(original).isAbsolute() || !QFileInfo(original).isFile()))
            return false;
    }
    return !reader.hasError();
}

bool startPattimage(const QString &file)
{
    const QDir dir(QCoreApplication::applicationDirPath() + "/../PattiCreative");
    const auto exe = dir.absoluteFilePath("Pattimage.exe");
    if (!QFileInfo(exe).isFile())
        return false;
    QProcess app;
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto key : {"QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QML2_IMPORT_PATH",
                           "QML_IMPORT_PATH", "PYTHONHOME", "PYTHONPATH"})
        env.remove(key);
    env.insert("PYINSTALLER_RESET_ENVIRONMENT", "1");
    app.setProcessEnvironment(env);
    app.setProgram(exe);
    app.setWorkingDirectory(dir.absolutePath());
    app.setArguments({file});
    return app.startDetached();
}
} // namespace

void MainWindow::on_actionFrameToPattimage_triggered()
{
    const int frame = timelineDock()->position();
    if (!MLT.isMultitrack() || frame < 0 || frame >= MLT.producer()->get_length()) {
        showStatusMessage(tr("Select a frame in the Program timeline first."));
        return;
    }
    const QSize size(MLT.profile().width(), MLT.profile().height());
    if (size.isEmpty() || size.width() > 16384 || size.height() > 16384
        || qint64(size.width()) * size.height() > 32000000) {
        showStatusMessage(tr("This project exceeds Pattimage's 32 MP working limit."));
        return;
    }
    auto xml = MLT.XML(MLT.producer(), true, false);
    if (xml.isEmpty() || !originalsAvailable(xml) || !ProxyManager::filterXML(xml, QString())) {
        showStatusMessage(tr("Frame export needs the original media. Reconnect missing sources first."));
        return;
    }

    const auto folder = exchangeFolder("Frames");
    if (folder.isEmpty()) {
        showStatusMessage(tr("Cannot create the Studio Frames folder."));
        return;
    }
    auto title = QFileInfo(fileName()).completeBaseName().left(48);
    title.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N} _-]")), "_");
    const QString name = QStringLiteral("Frame-%1-%2-%3-%4.png")
        .arg(title.isEmpty() ? QStringLiteral("Untitled") : title)
        .arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss"))
        .arg(frame).arg(QUuid::createUuid().toString(QUuid::Id128).left(10));
    const auto file = QDir(folder).filePath(name);
    auto stage = std::make_shared<QTemporaryDir>(folder + "/pending-XXXXXX");
    if (!stage->isValid()) {
        showStatusMessage(tr("Cannot prepare a frame export."));
        return;
    }
    const auto png = stage->filePath("frame.png");
    const QStringList args{QStringLiteral("in=%1").arg(frame), QStringLiteral("out=%1").arg(frame),
                           "-consumer", "avformat:" + png, "an=1", "vcodec=png",
                           "pix_fmt=rgba", "f=image2", "update=1", "real_time=-1"};
    auto job = new MeltJob(file, xml, args, MLT.profile().frame_rate_num(),
                           MLT.profile().frame_rate_den());
    job->setLabel(tr("Pattimage · Frame %1").arg(frame));
    connect(job, &AbstractJob::finished, this, [this, stage, png, file, size](AbstractJob *, bool ok) {
        if (!ok || QImageReader(png).read().size() != size || !QFile::rename(png, file)) {
            showStatusMessage(tr("Frame export failed or was canceled. Check Jobs."));
            return;
        }
        stage->remove();
        if (!startPattimage(file))
            showStatusMessage(tr("Frame saved. Open it from Patti Hub or %1").arg(file), 12);
        else
            showStatusMessage(tr("Sent a full-resolution frame to Pattimage."));
    }, Qt::SingleShotConnection);
    JOBS.add(job);
    showStatusMessage(tr("Frame %1 queued for Pattimage.").arg(frame));
}

void MainWindow::on_actionImportArtwork_triggered()
{
    const auto folder = exchangeFolder("Artwork");
    if (folder.isEmpty()) {
        showStatusMessage(tr("Cannot open the shared artwork folder."));
        return;
    }
    const auto files = QFileDialog::getOpenFileNames(this, tr("Add artwork to Media"), folder,
                                                     tr("Artwork (*.png)"));
    if (files.isEmpty())
        return;
    QList<QUrl> urls;
    for (const auto &file : files)
        urls << QUrl::fromLocalFile(file);
    QMimeData mime;
    mime.setUrls(urls);
    playlistDock()->model()->dropMimeData(&mime, Qt::CopyAction, -1, 0, QModelIndex());
    playlistDock()->show();
    playlistDock()->raise();
}
