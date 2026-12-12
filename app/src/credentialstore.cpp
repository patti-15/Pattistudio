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

#include "credentialstore.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#else
#include <QHash>
#include <QMutex>
#endif

namespace CredentialStore {

QString targetName(const QString &name)
{
    return QStringLiteral("Pattistudio:") + name;
}

#ifdef Q_OS_WIN

bool isPersistent()
{
    return true;
}

bool write(const QString &name, const QString &secret)
{
    const auto target = targetName(name).toStdWString();
    const QByteArray blob = secret.toUtf8();
    CREDENTIALW cred = {};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target.c_str());
    cred.CredentialBlobSize = DWORD(blob.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char *>(blob.constData()));
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    static const wchar_t kUser[] = L"Pattistudio";
    cred.UserName = const_cast<LPWSTR>(kUser);
    return CredWriteW(&cred, 0) == TRUE;
}

QString read(const QString &name, bool *found)
{
    const auto target = targetName(name).toStdWString();
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &cred)) {
        if (found)
            *found = false;
        return QString();
    }
    const QString secret = QString::fromUtf8(reinterpret_cast<const char *>(cred->CredentialBlob),
                                             int(cred->CredentialBlobSize));
    CredFree(cred);
    if (found)
        *found = true;
    return secret;
}

bool remove(const QString &name)
{
    const auto target = targetName(name).toStdWString();
    if (CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0))
        return true;
    return GetLastError() == ERROR_NOT_FOUND;
}

#else // Session-only fallback for non-release platforms.

static QMutex s_mutex;
static QHash<QString, QString> s_secrets;

bool isPersistent()
{
    return false;
}

bool write(const QString &name, const QString &secret)
{
    QMutexLocker lock(&s_mutex);
    s_secrets.insert(targetName(name), secret);
    return true;
}

QString read(const QString &name, bool *found)
{
    QMutexLocker lock(&s_mutex);
    const auto it = s_secrets.constFind(targetName(name));
    if (found)
        *found = it != s_secrets.constEnd();
    return it != s_secrets.constEnd() ? it.value() : QString();
}

bool remove(const QString &name)
{
    QMutexLocker lock(&s_mutex);
    s_secrets.remove(targetName(name));
    return true;
}

#endif

} // namespace CredentialStore
