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

#include "updatedialog.h"

#include "Logger.h"
#include "updatechecker.h"

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

static const char *kPrimaryStyle
    = "QPushButton { background: #c8102e; color: white; border: 1px solid #e01f3d;"
      " border-radius: 6px; padding: 6px 22px; font-weight: bold; }"
      " QPushButton:hover { background: #e01f3d; }"
      " QPushButton:disabled { background: #5a2a32; color: #b8b8c0; }";

UpdateDialog::UpdateDialog(UpdateChecker *checker, QWidget *parent)
    : QDialog(parent)
    , m_checker(checker)
{
    setWindowTitle(tr("Patti'studio Update"));
    setModal(true);
    setMinimumWidth(520);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    m_title = new QLabel;
    QFont titleFont = m_title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.5);
    titleFont.setBold(true);
    m_title->setFont(titleFont);
    m_title->setWordWrap(true);

    m_detail = new QLabel;
    m_detail->setWordWrap(true);
    m_detail->setStyleSheet("color: #b8b8c0;");
    m_detail->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(8);
    m_progress->setStyleSheet("QProgressBar { background: #2a2a30; border: none; border-radius: 4px; }"
                              " QProgressBar::chunk { background: #c8102e; border-radius: 4px; }");

    m_notes = new QTextBrowser;
    m_notes->setOpenExternalLinks(true);
    m_notes->setMinimumHeight(200);
    m_notes->setStyleSheet("QTextBrowser { background: #17171b; border: 1px solid #3a3a40;"
                           " border-radius: 6px; padding: 6px; }");

    m_primary = new QPushButton;
    m_primary->setStyleSheet(kPrimaryStyle);
    m_primary->setDefault(true);
    m_secondary = new QPushButton;

    auto buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(m_secondary);
    buttons->addWidget(m_primary);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 20, 22, 16);
    layout->setSpacing(10);
    layout->addWidget(m_title);
    layout->addWidget(m_detail);
    layout->addWidget(m_progress);
    layout->addWidget(m_notes, 1);
    layout->addLayout(buttons);

    m_closeTimer = new QTimer(this);
    m_closeTimer->setInterval(1000);
    connect(m_closeTimer, &QTimer::timeout, this, [this]() {
        if (--m_closeCountdown <= 0) {
            m_closeTimer->stop();
            accept();
        } else {
            m_primary->setText(tr("Close (%1)").arg(m_closeCountdown));
        }
    });

    connect(m_primary, &QPushButton::clicked, this, [this]() {
        switch (m_page) {
        case Page::Available:
            if (UpdateChecker::isInstalledCopy()) {
                showDownloading();
                m_checker->downloadUpdate();
            } else {
                // A portable folder cannot update itself: open the download page.
                QDesktopServices::openUrl(QUrl(m_checker->releasePage()));
                reject();
            }
            break;
        case Page::Checking:
            reject();
            break;
        default:
            accept();
            break;
        }
    });
    connect(m_secondary, &QPushButton::clicked, this, [this]() {
        if (m_page == Page::Downloading)
            m_checker->cancelDownload();
        reject();
    });

    connect(m_checker, &UpdateChecker::checkFinished, this, [this](bool available) {
        if (available)
            showAvailable();
        else
            showUpToDate();
    });
    connect(m_checker, &UpdateChecker::checkFailed, this, [this](const QString &message) {
        showError(tr("Couldn't check for updates"),
                  tr("Patti'studio could not reach the update server (%1). You can keep working; "
                     "it checks again the next time it opens.")
                      .arg(message));
    });
    connect(m_checker,
            &UpdateChecker::downloadProgress,
            this,
            [this](qint64 received, qint64 total, double speed) {
                if (total > 0) {
                    m_progress->setRange(0, 1000);
                    m_progress->setValue(int(1000.0 * received / total));
                }
                QString text = total > 0 ? tr("%1 of %2").arg(formatSize(received), formatSize(total))
                                         : formatSize(received);
                if (speed > 0) {
                    text += QStringLiteral("  ·  %1/s").arg(formatSize(qint64(speed)));
                    if (total > received)
                        text += QStringLiteral("  ·  ")
                                + tr("about %1 left").arg(formatDuration((total - received) / speed));
                }
                m_detail->setText(text);
            });
    connect(m_checker, &UpdateChecker::verifying, this, [this]() {
        m_title->setText(tr("Checking the download..."));
        m_progress->setRange(0, 0);
        m_secondary->setEnabled(false);
    });
    connect(m_checker, &UpdateChecker::readyToInstall, this, [this]() {
        m_title->setText(tr("Installing Patti'studio %1").arg(m_checker->latestVersion()));
        m_detail->setText(tr("Patti'studio closes now, installs the update and opens again. "
                             "Your projects and settings are not changed."));
        m_progress->setRange(0, 1);
        m_progress->setValue(1);
        m_install = true;
        QTimer::singleShot(1500, this, &QDialog::accept);
    });
    connect(m_checker, &UpdateChecker::downloadFailed, this, [this](const QString &message) {
        showError(tr("The update could not be downloaded"),
                  tr("%1\n\nYou can keep working; Patti'studio offers the update again the next "
                     "time it opens.")
                      .arg(message));
    });

    showChecking();
    // Let the window paint before the network request starts.
    QTimer::singleShot(200, m_checker, &UpdateChecker::check);
}

void UpdateDialog::showChecking()
{
    m_page = Page::Checking;
    m_title->setText(tr("Checking for updates..."));
    m_detail->setText(tr("You have Patti'studio %1.").arg(m_checker->currentVersion()));
    m_progress->setRange(0, 0); // busy until the answer arrives (a few seconds at most)
    m_progress->show();
    m_notes->hide();
    m_primary->setText(tr("Skip"));
    m_primary->setStyleSheet(QString());
    m_secondary->hide();
    adjustSize();
}

void UpdateDialog::showUpToDate()
{
    m_page = Page::UpToDate;
    m_title->setText(QStringLiteral("✓  ") + tr("Patti'studio is up to date"));
    m_detail->setText(tr("You have the latest version, %1.").arg(m_checker->currentVersion()));
    m_progress->hide();
    m_notes->hide();
    m_primary->setStyleSheet(kPrimaryStyle);
    m_closeCountdown = 4;
    m_primary->setText(tr("Close (%1)").arg(m_closeCountdown));
    m_secondary->hide();
    m_closeTimer->start();
    adjustSize();
}

void UpdateDialog::showAvailable()
{
    m_page = Page::Available;
    const qint64 size = m_checker->setupSize();
    m_title->setText(tr("Patti'studio %1 is available").arg(m_checker->latestVersion()));
    QString detail = tr("You have %1.").arg(m_checker->currentVersion());
    if (size > 0) {
        // About 2.5 MB/s, a 20 Mbit/s connection; the real time shows while downloading.
        detail += QStringLiteral("  ") + tr("Download size: %1 (about %2 on a 20 Mbit/s connection).")
                                            .arg(formatSize(size), formatDuration(size / 2.5e6));
    }
    if (!UpdateChecker::isInstalledCopy())
        detail += QStringLiteral("\n")
                  + tr("This is a portable copy: download the new version from the release page.");
    m_detail->setText(detail);
    m_progress->hide();
    QString notes = m_checker->releaseNotes().trimmed();
    if (notes.isEmpty())
        notes = tr("No notes for this version.");
    m_notes->setMarkdown(QStringLiteral("# ") + tr("What's new") + QStringLiteral("\n\n") + notes);
    m_notes->show();
    m_primary->setStyleSheet(kPrimaryStyle);
    m_primary->setText(UpdateChecker::isInstalledCopy() ? tr("Update Now") : tr("Open Download Page"));
    m_secondary->setText(tr("Later"));
    m_secondary->show();
    m_secondary->setEnabled(true);
    resize(qMax(width(), 620), qMax(height(), 520));
}

void UpdateDialog::showDownloading()
{
    m_page = Page::Downloading;
    m_title->setText(tr("Downloading Patti'studio %1...").arg(m_checker->latestVersion()));
    m_detail->setText(tr("Starting the download..."));
    m_progress->setRange(0, 1000);
    m_progress->setValue(0);
    m_progress->show();
    m_primary->setEnabled(false);
    m_primary->setText(tr("Update Now"));
    m_secondary->setText(tr("Cancel"));
}

void UpdateDialog::showError(const QString &title, const QString &message)
{
    m_page = Page::Error;
    m_title->setText(title);
    m_detail->setText(message);
    m_progress->hide();
    m_notes->hide();
    m_primary->setEnabled(true);
    m_primary->setStyleSheet(kPrimaryStyle);
    m_primary->setText(tr("Close"));
    m_secondary->hide();
    adjustSize();
}

QString UpdateDialog::formatSize(qint64 bytes)
{
    if (bytes >= 1000 * 1000)
        return tr("%1 MB").arg(bytes / 1e6, 0, 'f', 1);
    return tr("%1 KB").arg(qMax<qint64>(1, bytes / 1000));
}

QString UpdateDialog::formatDuration(double seconds)
{
    const int s = qMax(1, int(seconds + 0.5));
    if (s < 60)
        return s == 1 ? tr("1 second") : tr("%1 seconds").arg(s);
    const int m = (s + 30) / 60;
    return m == 1 ? tr("1 minute") : tr("%1 minutes").arg(m);
}
