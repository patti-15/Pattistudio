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

#include "updatechecker.h"
#include <QSet>
#include <QHash>

#include "Logger.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

#include <QCoreApplication>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QVersionNumber>

// Release sources, newest release wins. The releases-only repository stays
// public when the main repository becomes private (docs/development/RELEASE_GUIDE.md).
// Override with the setting updates/sources (comma-separated owner/name).
static const char *kDefaultSources = "patti-15/pattistudio-releases,patti-15/Pattistudio";

static QNetworkRequest makeRequest(const QUrl &url, int timeoutMs = 60000)
{
    QNetworkRequest request(url);
    // A generic client name; no user or machine details.
    request.setHeader(QNetworkRequest::UserAgentHeader, "Pattistudio-Updater");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(timeoutMs);
    return request;
}

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{}

bool UpdateChecker::isInstalledCopy()
{
    // The installer puts unins000.exe next to the bin folder.
    QDir dir(QCoreApplication::applicationDirPath());
    return dir.cdUp() && dir.exists("unins000.exe");
}

bool UpdateChecker::isReleaseVersion()
{
    // Development builds use a date as version (26.12.09); nothing to compare.
    const auto current = QVersionNumber::fromString(QCoreApplication::applicationVersion());
    return !current.isNull() && current.majorVersion() <= 50;
}

QString UpdateChecker::currentVersion() const
{
    // For the UI test: pretend to be an older version to show the update page.
    const QString fake = qEnvironmentVariable("PATTISTUDIO_UPDATE_TEST_VERSION");
    return fake.isEmpty() ? QCoreApplication::applicationVersion() : fake;
}

QStringList UpdateChecker::sources()
{
    QStringList result;
    const QString value = QSettings().value("updates/sources", kDefaultSources).toString();
    for (auto source : value.split(',', Qt::SkipEmptyParts)) {
        source = source.trimmed();
        // owner/name only: letters, digits, '-', '_' and '.'.
        static const QRegularExpression valid("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$");
        if (valid.match(source).hasMatch())
            result << source;
    }
    return result;
}

void UpdateChecker::check()
{
    m_bestTag.clear();
    m_bestRelease = QJsonObject();
    m_failedReplies = 0;
    m_lastError.clear();
    const auto list = sources();
    m_pendingReplies = list.size();
    if (list.isEmpty()) {
        emit checkFinished(false);
        return;
    }
    for (const auto &source : list) {
        const QUrl url(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(source));
        auto reply = m_network->get(makeRequest(url, 20000));
        connect(reply, &QNetworkReply::finished, this, [this, reply]() { onReleaseReply(reply); });
    }
}

void UpdateChecker::onReleaseReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error() == QNetworkReply::NoError) {
        const QJsonObject release = QJsonDocument::fromJson(reply->readAll()).object();
        QString tag = release.value("tag_name").toString();
        if (tag.startsWith('v'))
            tag.remove(0, 1);
        const auto version = QVersionNumber::fromString(tag);
        if (!version.isNull()
            && (m_bestTag.isEmpty() || version > QVersionNumber::fromString(m_bestTag))) {
            m_bestTag = tag;
            m_bestRelease = release;
        }
    } else {
        // A missing or private repository answers 404; that is not an error here.
        LOG_INFO() << "update source" << reply->url().path() << reply->errorString();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 404) {
            ++m_failedReplies;
            m_lastError = reply->errorString();
        }
    }
    if (--m_pendingReplies <= 0)
        finishCheck();
}

void UpdateChecker::finishCheck()
{
    const QJsonObject release = m_bestRelease;
    const auto latest = QVersionNumber::fromString(m_bestTag);
    const auto current = QVersionNumber::fromString(currentVersion());
    LOG_INFO() << "update check: current" << current.toString() << "latest" << latest.toString();
    if (latest.isNull() && m_failedReplies > 0) {
        emit checkFailed(m_lastError);
        return;
    }
    if (latest.isNull() || latest <= current) {
        emit checkFinished(false);
        return;
    }
    m_setupUrl.clear();
    m_sha256Url.clear();
    m_expectedSize = 0;
    for (const auto &value : release.value("assets").toArray()) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value("name").toString();
        const QString url = asset.value("browser_download_url").toString();
        if (name.endsWith("-Setup.exe", Qt::CaseInsensitive)) {
            m_setupName = name;
            m_setupUrl = url;
            m_expectedSize = asset.value("size").toInteger();
        } else if (name.endsWith("-Setup.exe.sha256", Qt::CaseInsensitive)) {
            m_sha256Url = url;
        }
    }
    m_version = latest.toString();
    m_notes = release.value("body").toString();
    m_releasePage = release.value("html_url").toString();
    if (m_setupUrl.isEmpty() || m_sha256Url.isEmpty()) {
        emit checkFinished(false);
        return;
    }
    emit checkFinished(true);
}

void UpdateChecker::downloadUpdate()
{
    if (m_setupUrl.isEmpty() || m_sha256Url.isEmpty()) {
        emit downloadFailed(tr("No update to download."));
        return;
    }
    // Fetch the checksum first, then the setup.
    auto shaReply = m_network->get(makeRequest(QUrl(m_sha256Url)));
    connect(shaReply, &QNetworkReply::finished, this, [this, shaReply]() {
        shaReply->deleteLater();
        if (shaReply->error() != QNetworkReply::NoError) {
            emit downloadFailed(shaReply->errorString());
            return;
        }
        m_expectedSha256
            = QString::fromLatin1(shaReply->readAll()).section(' ', 0, 0).trimmed().toLower();
        if (m_expectedSha256.size() != 64) {
            emit downloadFailed(tr("The update's checksum file is not valid."));
            return;
        }
        download();
    });
}

void UpdateChecker::download()
{
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    dir.mkpath("Pattistudio-Update");
    dir.cd("Pattistudio-Update");
    const QString path = dir.filePath(m_setupName);
    if (QFile::exists(path)) {
        emit verifying();
        verifyAndFinish(path); // downloaded earlier
        if (!m_installer.isEmpty())
            return;
        QFile::remove(path);
    }
    auto reply = m_network->get(makeRequest(QUrl(m_setupUrl), 120000));
    m_downloadReply = reply;
    auto file = new QFile(path + ".part", reply);
    if (!file->open(QIODevice::WriteOnly)) {
        reply->abort();
        emit downloadFailed(tr("Cannot write the update to %1.").arg(QDir::toNativeSeparators(dir.path())));
        return;
    }
    m_downloadTimer.start();
    connect(reply, &QNetworkReply::readyRead, this, [reply, file]() { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total <= 0)
            total = m_expectedSize;
        const double seconds = qMax<qint64>(1, m_downloadTimer.elapsed()) / 1000.0;
        emit downloadProgress(received, total, received / seconds);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, path]() {
        reply->deleteLater();
        m_downloadReply = nullptr;
        file->write(reply->readAll());
        file->close();
        if (reply->error() != QNetworkReply::NoError) {
            LOG_WARNING() << "update download failed:" << reply->errorString();
            QFile::remove(path + ".part");
            if (reply->error() != QNetworkReply::OperationCanceledError)
                emit downloadFailed(reply->errorString());
            return;
        }
        QFile::remove(path);
        QFile::rename(path + ".part", path);
        emit verifying();
        verifyAndFinish(path);
        if (m_installer.isEmpty())
            emit downloadFailed(tr("The downloaded update is damaged (size or checksum). Try again later."));
    });
}

void UpdateChecker::cancelDownload()
{
    if (m_downloadReply)
        m_downloadReply->abort();
}

void UpdateChecker::verifyAndFinish(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    if (m_expectedSize > 0 && f.size() != m_expectedSize) {
        LOG_WARNING() << "update size mismatch" << f.size() << m_expectedSize;
        return;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(&f);
    const QString actual = QString::fromLatin1(hash.result().toHex());
    if (actual != m_expectedSha256) {
        LOG_WARNING() << "update checksum mismatch";
        return;
    }
    m_installer = path;
    LOG_INFO() << "update ready" << m_version << path;
    emit readyToInstall();
}

bool UpdateChecker::startInstaller(bool relaunch)
{
    if (m_installer.isEmpty())
        return false;
    QStringList args{"/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/SP-"};
    if (relaunch)
        args << "/RELAUNCH";
    LOG_INFO() << "starting update" << m_installer << args;
    return QProcess::startDetached(m_installer, args);
}

#ifdef Q_OS_WIN
namespace {
struct WindowSearch
{
    DWORD pid;
    bool found;
};

BOOL CALLBACK findVisibleWindow(HWND hwnd, LPARAM data)
{
    auto search = reinterpret_cast<WindowSearch *>(data);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == search->pid && IsWindowVisible(hwnd)) {
        search->found = true;
        return FALSE;
    }
    return TRUE;
}

bool hasVisibleWindow(DWORD pid)
{
    WindowSearch search{pid, false};
    EnumWindows(findVisibleWindow, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

// Calls `visit(pid, path)` for every other process started from this
// installation (the folder above bin).
template<typename Visit>
void forEachInstalledProcess(Visit visit)
{
    QDir root(QCoreApplication::applicationDirPath());
    root.cdUp();
    const QString prefix = QDir::cleanPath(root.absolutePath()).toLower() + "/";
    const DWORD self = GetCurrentProcessId();
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return;
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);
    // This window is started by a watchdog copy of the same program (it
    // restarts it if it crashes on startup: main.cpp), and a restart after a
    // language or theme change starts the next one from this one. None of
    // this window's ancestors ever holds the update: skip the whole chain.
    QHash<DWORD, DWORD> parentOf;
    for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
        parentOf.insert(entry.th32ProcessID, entry.th32ParentProcessID);
    QSet<DWORD> skip{self};
    for (DWORD pid = parentOf.value(self); pid && !skip.contains(pid); pid = parentOf.value(pid))
        skip.insert(pid);
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
        if (skip.contains(entry.th32ProcessID) || entry.th32ProcessID == 0)
            continue;
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
        if (!process)
            continue;
        wchar_t buffer[MAX_PATH * 2];
        DWORD size = DWORD(sizeof(buffer) / sizeof(buffer[0]));
        if (QueryFullProcessImageNameW(process, 0, buffer, &size)) {
            const QString path = QDir::cleanPath(
                QDir::fromNativeSeparators(QString::fromWCharArray(buffer, int(size))));
            if (path.toLower().startsWith(prefix))
                visit(entry.th32ProcessID, path);
        }
        CloseHandle(process);
    }
    CloseHandle(snapshot);
}

bool isStuckCopyOfThisProgram(DWORD pid, const QString &path)
{
    const QString self = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
    return QFileInfo(path).fileName().compare(self, Qt::CaseInsensitive) == 0
           && !hasVisibleWindow(pid);
}
} // namespace
#endif

int UpdateChecker::endStuckInstances()
{
    int ended = 0;
#ifdef Q_OS_WIN
    forEachInstalledProcess([&ended](DWORD pid, const QString &path) {
        if (!isStuckCopyOfThisProgram(pid, path))
            return;
        HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
        if (!process)
            return;
        if (TerminateProcess(process, 1)) {
            WaitForSingleObject(process, 3000);
            LOG_INFO() << "ended a copy of this program without a window" << pid << path;
            ++ended;
        }
        CloseHandle(process);
    });
#endif
    return ended;
}

int UpdateChecker::endOtherPrograms()
{
    int ended = 0;
#ifdef Q_OS_WIN
    forEachInstalledProcess([&ended](DWORD pid, const QString &path) {
        HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
        if (!process)
            return;
        if (TerminateProcess(process, 1)) {
            WaitForSingleObject(process, 5000);
            LOG_INFO() << "ended for the update" << pid << path;
            ++ended;
        }
        CloseHandle(process);
    });
#endif
    return ended;
}

QStringList UpdateChecker::busyProcesses()
{
    QStringList names;
#ifdef Q_OS_WIN
    forEachInstalledProcess([&names](DWORD pid, const QString &path) {
        // A copy of this editor without a window is a hung leftover that
        // endStuckInstances() ends; it does not hold the update.
        if (isStuckCopyOfThisProgram(pid, path))
            return;
        const QString name = QFileInfo(path).fileName();
        LOG_INFO() << "update waits for process" << pid << path;
        if (!names.contains(name, Qt::CaseInsensitive))
            names << name;
    });
#endif
    return names;
}
