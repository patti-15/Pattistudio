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

#ifndef CREDENTIALSTORE_H
#define CREDENTIALSTORE_H

#include <QString>

// Secrets (API keys) live only in the operating system credential store
// (AI-001). On Windows this is Credential Manager (generic credentials named
// "Pattistudio:<name>"). Other platforms are not release targets; there the
// secret is kept in memory for the running session only and never written to
// settings or disk.
namespace CredentialStore {

// Prefix of every credential target name.
QString targetName(const QString &name);
// True when secrets survive an application restart on this platform.
bool isPersistent();
bool write(const QString &name, const QString &secret);
// Returns an empty string when not found. *found tells "empty" from "missing".
QString read(const QString &name, bool *found = nullptr);
// Returns true if the credential is gone afterwards (also when it never existed).
bool remove(const QString &name);

} // namespace CredentialStore

#endif // CREDENTIALSTORE_H
