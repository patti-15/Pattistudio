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

#include <QRandomGenerator>
#include <QtTest/QtTest>

class TestCredentialStore : public QObject
{
    Q_OBJECT

private:
    QString m_name;

private slots:
    void init()
    {
        m_name = QStringLiteral("test/%1").arg(QRandomGenerator::system()->generate64(), 0, 16);
    }

    void cleanup() { CredentialStore::remove(m_name); }

    void targetNameHasPrefix()
    {
        QCOMPARE(CredentialStore::targetName("a/b"), QStringLiteral("Pattistudio:a/b"));
    }

    void persistenceMatchesPlatform()
    {
#ifdef Q_OS_WIN
        QVERIFY(CredentialStore::isPersistent());
#else
        QVERIFY(!CredentialStore::isPersistent());
#endif
    }

    void missingIsNotFound()
    {
        bool found = true;
        QCOMPARE(CredentialStore::read(m_name, &found), QString());
        QVERIFY(!found);
    }

    void roundTrip()
    {
        const QString secret = QStringLiteral("sk-test-çğıöşü-1234567890");
        QVERIFY(CredentialStore::write(m_name, secret));
        bool found = false;
        QCOMPARE(CredentialStore::read(m_name, &found), secret);
        QVERIFY(found);
    }

    void overwrite()
    {
        QVERIFY(CredentialStore::write(m_name, "first"));
        QVERIFY(CredentialStore::write(m_name, "second"));
        QCOMPARE(CredentialStore::read(m_name), QStringLiteral("second"));
    }

    void removeDeletes()
    {
        QVERIFY(CredentialStore::write(m_name, "to-delete"));
        QVERIFY(CredentialStore::remove(m_name));
        bool found = true;
        CredentialStore::read(m_name, &found);
        QVERIFY(!found);
    }

    void removeMissingSucceeds() { QVERIFY(CredentialStore::remove(m_name)); }
};

QTEST_GUILESS_MAIN(TestCredentialStore)
#include "test_credentialstore.moc"
