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

#include "homescreen.h"

#include "Logger.h"
#include "dialogs/newprojectdialog.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "settings.h"
#include "util.h"

#include <QCryptographicHash>
#include <QtConcurrent/QtConcurrent>
#include <QtWidgets>

namespace {
const char *kRed = "#e01f3d";

struct ProjectInfo
{
    QString path;
    QString name;
    QDateTime modified;
    double seconds{-1};
    qint64 bytes{0};
};

QString relativeTime(const QDateTime &when)
{
    const qint64 s = when.secsTo(QDateTime::currentDateTime());
    if (s < 60)
        return HomeScreen::tr("just now");
    if (s < 3600)
        return HomeScreen::tr("%n minute(s) ago", nullptr, int(s / 60));
    if (s < 86400)
        return HomeScreen::tr("%n hour(s) ago", nullptr, int(s / 3600));
    if (s < 7 * 86400)
        return HomeScreen::tr("%n day(s) ago", nullptr, int(s / 86400));
    if (s < 30 * 86400)
        return HomeScreen::tr("%n week(s) ago", nullptr, int(s / (7 * 86400)));
    return QLocale().toString(when.date(), QLocale::ShortFormat);
}

QString sizeText(qint64 bytes)
{
    if (bytes >= 1000LL * 1000 * 1000)
        return QStringLiteral("%1 GB").arg(bytes / 1e9, 0, 'f', 1);
    if (bytes >= 1000LL * 1000)
        return QStringLiteral("%1 MB").arg(bytes / 1e6, 0, 'f', 0);
    return QStringLiteral("%1 KB").arg(qMax<qint64>(1, bytes / 1000));
}

// "00:01:02.500" -> seconds; -1 if not a clock time.
double clockSeconds(const QString &text)
{
    const auto parts = text.split(':');
    if (parts.size() != 3)
        return -1;
    return parts[0].toDouble() * 3600 + parts[1].toDouble() * 60 + parts[2].toDouble();
}

// Duration of a project: the longest tractor out point in the file.
double projectSeconds(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return -1;
    const QString xml = QString::fromUtf8(f.read(4 * 1024 * 1024));
    static const QRegularExpression re(QStringLiteral("<tractor[^>]*\\bout=\"([0-9:.]+)\""));
    double best = -1;
    auto it = re.globalMatch(xml);
    while (it.hasNext())
        best = qMax(best, clockSeconds(it.next().captured(1)));
    return best;
}

// Size of the project folder (its own folder only), or of the file.
qint64 projectBytes(const QFileInfo &info)
{
    const QDir dir = info.absoluteDir();
    if (dir.dirName() != info.completeBaseName())
        return info.size();
    qint64 total = 0;
    int count = 0;
    QDirIterator it(dir.absolutePath(), QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext() && count < 5000) {
        it.next();
        total += it.fileInfo().size();
        ++count;
    }
    return total;
}

QPushButton *sideButton(const QString &text, const QString &icon, bool primary = false)
{
    auto b = new QPushButton(QIcon::fromTheme(icon), text);
    b->setCursor(Qt::PointingHandCursor);
    b->setIconSize(QSize(18, 18));
    b->setMinimumHeight(primary ? 44 : 38);
    if (primary) {
        b->setStyleSheet(QStringLiteral(
                             "QPushButton { background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
                             " stop:0 #b0102a, stop:1 #7a0b1d); color: white; border: 1px solid %1;"
                             " border-radius: 6px; text-align: left; padding-left: 16px;"
                             " font-size: 14px; font-weight: bold; }"
                             " QPushButton:hover { background: %1; }")
                             .arg(kRed));
    } else {
        b->setStyleSheet("QPushButton { background: transparent; color: #d8d8de; border: none;"
                         " text-align: left; padding-left: 16px; font-size: 14px; }"
                         " QPushButton:hover { background: #1e1e22; border-radius: 6px; }");
    }
    return b;
}
} // namespace

QString HomeScreen::thumbnailPath(const QString &projectFile)
{
    const QByteArray hash = QCryptographicHash::hash(
        QFileInfo(projectFile).absoluteFilePath().toUtf8(), QCryptographicHash::Md5);
    return QDir(Settings.appDataLocation())
        .filePath(QStringLiteral("project-thumbnails/%1.jpg").arg(QString::fromLatin1(hash.toHex())));
}

void HomeScreen::saveThumbnail(const QString &projectFile)
{
    if (!projectFile.endsWith(".mlt", Qt::CaseInsensitive))
        return;
    const QString out = thumbnailPath(projectFile);
    QDir().mkpath(QFileInfo(out).absolutePath());
    // Render from the saved file in the background; the editor is not touched.
    QtConcurrent::run([projectFile, out]() {
        Mlt::Profile profile;
        Mlt::Producer producer(profile, "xml", projectFile.toUtf8().constData());
        if (!producer.is_valid() || producer.get_length() < 1)
            return;
        profile.set_explicit(true);
        const double dar = profile.dar() > 0 ? profile.dar() : 16.0 / 9.0;
        const int h = 126;
        const int w = qMax(2, int(qRound(h * dar)) & ~1);
        QImage image = MLT.image(producer, producer.get_length() / 3, w, h);
        if (!image.isNull())
            image.save(out, "JPG", 85);
    });
}

HomeScreen::HomeScreen(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("pattistudioHome");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet("QWidget#pattistudioHome { background: #111114; }"
                  " QLabel { color: #e6e6ea; background: transparent; }");
    parent->installEventFilter(this);

    // Left column.
    auto logo = new QLabel;
    logo->setPixmap(QIcon(":/icons/pattistudio-logo-256.png").pixmap(40, 40));
    auto brand = new QLabel(QString::fromUtf8("Patti’studio"));
    brand->setStyleSheet("font-size: 20px; font-weight: 600;");
    auto brandRow = new QHBoxLayout;
    brandRow->addWidget(logo);
    brandRow->addWidget(brand, 1);

    auto newButton = sideButton(tr("New Project"), "list-add", true);
    connect(newButton, &QPushButton::clicked, this, [this]() { newProject(0); });
    auto openButton = sideButton(tr("Open Project"), "document-open");
    connect(openButton, &QPushButton::clicked, this, &HomeScreen::openProject);
    auto homeButton = sideButton(tr("Home"), "go-home");
    homeButton->setStyleSheet(QStringLiteral(
                                  "QPushButton { background: #1e1e22; color: white; border: none;"
                                  " border-left: 3px solid %1; text-align: left; padding-left: 13px;"
                                  " font-size: 14px; }")
                                  .arg(kRed));
    connect(homeButton, &QPushButton::clicked, this, &HomeScreen::refresh);

    // New project shortcuts, as in the reference.
    auto presets = new QFrame;
    presets->setObjectName("homePresets");
    presets->setStyleSheet("QFrame#homePresets { background: #17171a; border: 1px solid #2a2a2f;"
                           " border-radius: 8px; }");
    auto presetsLayout = new QVBoxLayout(presets);
    presetsLayout->setContentsMargins(12, 10, 12, 10);
    auto presetsTitle = new QLabel(tr("New Project"));
    presetsTitle->setStyleSheet("font-weight: 600;");
    presetsLayout->addWidget(presetsTitle);
    const QList<QPair<QString, int>> shapes = {{tr("16:9 (YouTube)"), 0},
                                               {tr("9:16 (Reels / Shorts)"), 1},
                                               {tr("1:1 (Instagram)"), 2},
                                               {tr("Custom..."), 0}};
    for (const auto &s : shapes) {
        auto link = new QPushButton(s.first);
        link->setCursor(Qt::PointingHandCursor);
        link->setStyleSheet("QPushButton { background: transparent; color: #b8b8c0; border: none;"
                            " text-align: left; padding: 4px 2px; }"
                            " QPushButton:hover { color: white; }");
        const int shape = s.second;
        connect(link, &QPushButton::clicked, this, [this, shape]() { newProject(shape); });
        presetsLayout->addWidget(link);
    }

    auto left = new QWidget;
    left->setFixedWidth(250);
    left->setObjectName("homeLeft");
    left->setStyleSheet("QWidget#homeLeft { background: #0e0e10; border-right: 1px solid #222226; }");
    auto leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(20, 20, 20, 20);
    leftLayout->setSpacing(8);
    leftLayout->addLayout(brandRow);
    leftLayout->addSpacing(24);
    leftLayout->addWidget(newButton);
    leftLayout->addWidget(openButton);
    leftLayout->addSpacing(24);
    leftLayout->addWidget(homeButton);
    leftLayout->addStretch(1);
    leftLayout->addWidget(presets);

    // Banner.
    auto banner = new QFrame;
    banner->setObjectName("homeBanner");
    banner->setMinimumHeight(150);
    banner->setMaximumHeight(190);
    banner->setStyleSheet("QFrame#homeBanner { border-radius: 10px; border: 1px solid #2a1418;"
                          " background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #141417,"
                          " stop:0.55 #1d0d11, stop:1 #5e0a19); }");
    auto bannerTitle = new QLabel(
        tr("Create<br>Something <span style=\"color:%1\">Amazing</span>").arg(kRed));
    bannerTitle->setTextFormat(Qt::RichText);
    bannerTitle->setStyleSheet("font-size: 30px; font-weight: 300;");
    auto bannerText = new QLabel(tr("Edit  ·  Color  ·  Add Effects  ·  Tell Your Story"));
    bannerText->setStyleSheet("color: #9a9aa2; font-size: 14px;");
    auto editorButton = new QPushButton(tr("Go to the editor"));
    editorButton->setCursor(Qt::PointingHandCursor);
    editorButton->setToolTip(tr("Close Home and work without opening a project"));
    editorButton->setStyleSheet("QPushButton { background: transparent; color: white;"
                                " border: 1px solid #d8d8de; border-radius: 18px; padding: 8px 18px; }"
                                " QPushButton:hover { border-color: #e01f3d; }");
    connect(editorButton, &QPushButton::clicked, this, &QWidget::hide);
    auto bannerLayout = new QHBoxLayout(banner);
    bannerLayout->setContentsMargins(40, 24, 30, 24);
    auto bannerTexts = new QVBoxLayout;
    bannerTexts->addStretch(1);
    bannerTexts->addWidget(bannerTitle);
    bannerTexts->addWidget(bannerText);
    bannerTexts->addStretch(1);
    bannerLayout->addLayout(bannerTexts, 1);
    bannerLayout->addWidget(editorButton, 0, Qt::AlignBottom);

    // Recent projects.
    auto recentTitle = new QLabel(tr("Recent Projects"));
    recentTitle->setStyleSheet("font-size: 17px; font-weight: 600;");
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search projects..."));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(220);
    connect(m_search, &QLineEdit::textChanged, this, &HomeScreen::refresh);
    m_sort = new QComboBox;
    m_sort->addItem(tr("Last Modified"));
    m_sort->addItem(tr("Name"));
    m_sort->addItem(tr("Size"));
    connect(m_sort, &QComboBox::currentIndexChanged, this, &HomeScreen::refresh);
    auto recentHeader = new QHBoxLayout;
    recentHeader->addWidget(recentTitle);
    recentHeader->addStretch(1);
    recentHeader->addWidget(m_search);
    recentHeader->addWidget(m_sort);

    m_list = new QListWidget;
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setSpacing(4);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setStyleSheet(QStringLiteral(
                              "QListWidget { background: transparent; outline: none; }"
                              " QListWidget::item { background: #17171a; border: 1px solid #222226;"
                              " border-radius: 8px; }"
                              " QListWidget::item:hover { background: #1d1d21; }"
                              " QListWidget::item:selected { background: #1d1013; border: 1px solid %1;"
                              " border-left: 4px solid %1; }")
                              .arg(kRed));
    connect(m_list, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        openRecent(item->data(Qt::UserRole).toString());
    });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        openRecent(item->data(Qt::UserRole).toString());
    });
    m_empty = new QLabel(tr("No projects yet. Start with New Project."));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setStyleSheet("color: #8a8a92; font-size: 14px; padding: 40px;");

    auto main = new QVBoxLayout;
    main->setContentsMargins(24, 20, 24, 20);
    main->setSpacing(16);
    main->addWidget(banner);
    main->addLayout(recentHeader);
    main->addWidget(m_empty);
    main->addWidget(m_list, 1);

    auto layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(left);
    layout->addLayout(main, 1);

    hide();
}

bool HomeScreen::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parent() && event->type() == QEvent::Resize && isVisible())
        setGeometry(parentWidget()->rect());
    return QWidget::eventFilter(watched, event);
}

void HomeScreen::paintEvent(QPaintEvent *event)
{
    QStyleOption opt;
    opt.initFrom(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
    QWidget::paintEvent(event);
}

void HomeScreen::showHome()
{
    setGeometry(parentWidget()->rect());
    refresh();
    show();
    raise();
    m_list->setFocus();
}

void HomeScreen::refresh()
{
    QList<ProjectInfo> projects;
    const QString search = m_search->text().trimmed();
    QSet<QString> seen;
    for (const auto &path : Settings.recent()) {
        if (!path.endsWith(".mlt", Qt::CaseInsensitive) || seen.contains(path))
            continue;
        QFileInfo info(path);
        if (!info.exists())
            continue;
        seen.insert(path);
        if (!search.isEmpty() && !info.completeBaseName().contains(search, Qt::CaseInsensitive)
            && !path.contains(search, Qt::CaseInsensitive))
            continue;
        ProjectInfo p;
        p.path = info.absoluteFilePath();
        p.name = info.completeBaseName();
        p.modified = info.lastModified();
        p.seconds = projectSeconds(path);
        p.bytes = projectBytes(info);
        projects.append(p);
        if (projects.size() >= 50)
            break;
    }
    switch (m_sort->currentIndex()) {
    case 1:
        std::sort(projects.begin(), projects.end(), [](const ProjectInfo &a, const ProjectInfo &b) {
            return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
        });
        break;
    case 2:
        std::sort(projects.begin(), projects.end(), [](const ProjectInfo &a, const ProjectInfo &b) {
            return a.bytes > b.bytes;
        });
        break;
    default:
        std::sort(projects.begin(), projects.end(), [](const ProjectInfo &a, const ProjectInfo &b) {
            return a.modified > b.modified;
        });
    }

    m_list->clear();
    for (const auto &p : projects) {
        auto row = new QWidget;
        row->setAttribute(Qt::WA_TranslucentBackground);
        auto h = new QHBoxLayout(row);
        h->setContentsMargins(14, 8, 10, 8);
        h->setSpacing(18);
        auto thumb = new QLabel;
        thumb->setFixedSize(112, 63);
        thumb->setAlignment(Qt::AlignCenter);
        thumb->setStyleSheet("background: #0b0b0d; border-radius: 5px;");
        QPixmap pix(thumbnailPath(p.path));
        if (!pix.isNull())
            thumb->setPixmap(pix.scaled(thumb->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        else
            thumb->setPixmap(QIcon(":/icons/pattistudio-logo-256.png").pixmap(34, 34));
        h->addWidget(thumb);
        auto names = new QVBoxLayout;
        auto name = new QLabel(p.name);
        name->setStyleSheet("font-size: 14px;");
        auto path = new QLabel(QDir::toNativeSeparators(QFileInfo(p.path).absolutePath()));
        path->setStyleSheet("color: #8a8a92;");
        names->addStretch(1);
        names->addWidget(name);
        names->addWidget(path);
        names->addStretch(1);
        h->addLayout(names, 1);
        auto addColumn = [h](const QString &title, const QString &value) {
            auto v = new QVBoxLayout;
            auto t = new QLabel(title);
            t->setStyleSheet("color: #8a8a92;");
            auto val = new QLabel(value);
            v->addStretch(1);
            v->addWidget(t);
            v->addWidget(val);
            v->addStretch(1);
            auto w = new QWidget;
            w->setFixedWidth(130);
            w->setLayout(v);
            h->addWidget(w);
        };
        QString duration = QStringLiteral("--:--:--");
        if (p.seconds >= 0)
            duration = QTime(0, 0).addMSecs(qRound64(p.seconds * 1000)).toString("hh:mm:ss");
        addColumn(tr("Modified"), relativeTime(p.modified));
        addColumn(tr("Duration"), duration);
        addColumn(tr("Size"), sizeText(p.bytes));
        auto more = new QToolButton;
        more->setText(QString::fromUtf8("⋯"));
        more->setAutoRaise(true);
        more->setStyleSheet("QToolButton { color: #b8b8c0; font-size: 18px; border: none; }");
        const QString filePath = p.path;
        connect(more, &QToolButton::clicked, this, [this, more, filePath]() {
            showRowMenu(filePath, more->mapToGlobal(QPoint(0, more->height())));
        });
        h->addWidget(more);

        auto item = new QListWidgetItem(m_list);
        item->setData(Qt::UserRole, p.path);
        item->setToolTip(QDir::toNativeSeparators(p.path));
        item->setSizeHint(QSize(100, 80));
        m_list->setItemWidget(item, row);
    }
    m_empty->setVisible(projects.isEmpty());
    m_list->setVisible(!projects.isEmpty());
    if (!search.isEmpty() && projects.isEmpty()) {
        m_empty->setText(tr("No project matches \"%1\".").arg(search));
        m_empty->setVisible(true);
    } else {
        m_empty->setText(tr("No projects yet. Start with New Project."));
    }
}

void HomeScreen::newProject(int shape)
{
    NewProjectDialog dialog(shape, this);
    if (dialog.exec() == QDialog::Accepted)
        hide();
}

void HomeScreen::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this,
                                                      tr("Open Project"),
                                                      Settings.projectsFolder(),
                                                      tr("Patti'studio projects (*.mlt)"),
                                                      nullptr,
                                                      Util::getFileDialogOptions());
    if (!path.isEmpty())
        openRecent(path);
}

void HomeScreen::openRecent(const QString &path)
{
    if (path.isEmpty())
        return;
    hide();
    MAIN.open(path);
}

void HomeScreen::showRowMenu(const QString &path, const QPoint &globalPos)
{
    QMenu menu(this);
    menu.addAction(tr("Open"), this, [this, path]() { openRecent(path); });
    menu.addAction(tr("Show in Folder"), this, [path]() {
        Util::showInFolder(path);
    });
    menu.addAction(tr("Remove from List"), this, [this, path]() {
        QStringList recent = Settings.recent();
        recent.removeAll(path);
        recent.removeAll(QDir::toNativeSeparators(path));
        Settings.setRecent(recent);
        refresh();
    });
    menu.exec(globalPos);
}
