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

#include <QObject>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;

// Patti'studio (DIST-001): looks for a newer release on GitHub at start,
// in every source repository (by default the public releases-only repository
// and the main repository; the newest release wins, so the main repository
// can become private later without breaking updates),
// downloads its setup in the background, checks its size and SHA-256, and
// installs it silently when the app closes (or at once, after the user
// agrees). Only the public release list is read; nothing is sent about the
// user. Turned off by Settings > "no upgrade" or --noupgrade, and only active
// in an installed copy (a portable folder only gets a notice).
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QObject *parent = nullptr);

    void checkSoon();
    bool hasPendingInstall() const { return !m_installer.isEmpty(); }
    // Runs the downloaded setup silently; it restarts Patti'studio when done.
    bool startInstaller(bool relaunch);

    static bool isInstalledCopy();

signals:
    void updateReady(const QString &version);
    void updateAvailable(const QString &version, const QString &url);

private:
    void check();
    void onReleaseReply(QNetworkReply *reply);
    void finishCheck();
    static QStringList sources();
    void download(const QString &url, const QString &fileName, qint64 size);
    void verifyAndFinish(const QString &path);

    QNetworkAccessManager *m_network;
    int m_pendingReplies{0};
    QString m_bestTag;
    QJsonObject m_bestRelease;
    QString m_version;
    QString m_sha256Url;
    QString m_expectedSha256;
    qint64 m_expectedSize{0};
    QString m_installer;
};

#endif // UPDATECHECKER_H
