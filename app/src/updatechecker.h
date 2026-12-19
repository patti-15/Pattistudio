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

#ifndef UPDATECHECKER_H
#define UPDATECHECKER_H

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;

// Patti'studio (DIST-001): looks for a newer release on GitHub, in every
// source repository (by default the public releases-only repository and the
// main repository; the newest release wins, so the main repository can
// become private later without breaking updates). The update window
// (UpdateDialog) drives it: check(), then downloadUpdate() when the user
// agrees; the setup's size and SHA-256 are checked before it runs. Only the
// public release list is read; nothing is sent about the user.
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QObject *parent = nullptr);

    void check();
    void downloadUpdate();
    void cancelDownload();
    // Runs the downloaded setup silently; it restarts Patti'studio when done.
    bool startInstaller(bool relaunch);

    QString currentVersion() const;
    QString latestVersion() const { return m_version; }
    QString releaseNotes() const { return m_notes; }
    QString releasePage() const { return m_releasePage; }
    qint64 setupSize() const { return m_expectedSize; }
    bool hasPendingInstall() const { return !m_installer.isEmpty(); }

    static bool isInstalledCopy();
    // Patti'studio: programs from this installation that are still running
    // (another editor window, a render or proxy engine, Hub, Pattimage).
    // The installer replaces their files, so it must wait for them.
    static QStringList busyProcesses();
    // Ends copies of this program from the same installation that have no
    // visible window (a window closed but its process hung). The watchdog
    // parent of this window is never counted: it showed as "other running
    // programs: pattistudio.exe" and held every update (owner report
    // 2026-12-16). Returns how many were ended.
    static int endStuckInstances();
    // Ends every other program started from this installation (other
    // Patti'studio windows, render engines, Hub, Pattimage) when the user
    // chooses to install now. Returns how many were ended.
    static int endOtherPrograms();
    static bool isReleaseVersion();

signals:
    void checkFinished(bool updateAvailable);
    void checkFailed(const QString &message);
    void downloadProgress(qint64 received, qint64 total, double bytesPerSecond);
    void verifying();
    void readyToInstall();
    void downloadFailed(const QString &message);

private:
    void onReleaseReply(QNetworkReply *reply);
    void finishCheck();
    static QStringList sources();
    void download();
    void verifyAndFinish(const QString &path);

    QNetworkAccessManager *m_network;
    QNetworkReply *m_downloadReply{nullptr};
    int m_pendingReplies{0};
    int m_failedReplies{0};
    QString m_lastError;
    QString m_bestTag;
    QJsonObject m_bestRelease;
    QString m_version;
    QString m_notes;
    QString m_releasePage;
    QString m_setupUrl;
    QString m_setupName;
    QString m_sha256Url;
    QString m_expectedSha256;
    qint64 m_expectedSize{0};
    QString m_installer;
    QElapsedTimer m_downloadTimer;
};

#endif // UPDATECHECKER_H
