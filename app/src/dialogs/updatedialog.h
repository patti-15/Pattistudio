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

#ifndef UPDATEDIALOG_H
#define UPDATEDIALOG_H

#include <QDialog>

class UpdateChecker;
class QLabel;
class QProgressBar;
class QPushButton;
class QTextBrowser;
class QTimer;

// Patti'studio: the update window shown when the app opens. It checks for a
// newer version (with a progress bar), says when the app is up to date, or
// shows the new version's notes and size with Update Now / Later; updating
// shows the download progress, speed and time left, then installs and
// restarts Patti'studio.
class UpdateDialog : public QDialog
{
    Q_OBJECT
public:
    explicit UpdateDialog(UpdateChecker *checker, QWidget *parent = nullptr);

    // True when the setup is downloaded and verified and the app should close
    // so it can run.
    bool installRequested() const { return m_install; }

private:
    void showChecking();
    void showUpToDate();
    void showAvailable();
    void showDownloading();
    void showError(const QString &title, const QString &message);
    static QString formatSize(qint64 bytes);
    static QString formatDuration(double seconds);

    UpdateChecker *m_checker;
    QLabel *m_title;
    QLabel *m_detail;
    QProgressBar *m_progress;
    QTextBrowser *m_notes;
    QPushButton *m_primary;
    QPushButton *m_secondary;
    QTimer *m_closeTimer;
    int m_closeCountdown{0};
    bool m_install{false};
    enum class Page { Checking, UpToDate, Available, Downloading, Error } m_page{Page::Checking};
};

#endif // UPDATEDIALOG_H
