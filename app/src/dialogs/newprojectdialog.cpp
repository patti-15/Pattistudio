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

#include "newprojectdialog.h"

#include "Logger.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "settings.h"
#include "util.h"

#include <MltProperties.h>
#include <QtWidgets>

namespace {
struct ShapeInfo
{
    const char *label;
    int num;
    int den;
};
const ShapeInfo kShapes[] = {
    {QT_TRANSLATE_NOOP("NewProjectDialog", "16:9 (YouTube, landscape)"), 16, 9},
    {QT_TRANSLATE_NOOP("NewProjectDialog", "9:16 (Reels, Shorts, TikTok)"), 9, 16},
    {QT_TRANSLATE_NOOP("NewProjectDialog", "1:1 (Instagram square)"), 1, 1},
    {QT_TRANSLATE_NOOP("NewProjectDialog", "4:5 (Instagram portrait)"), 4, 5},
};
const int kShortSides[] = {720, 1080, 1440, 2160};
const char *kResolutionNames[] = {"720p", "1080p", "2K (1440p)", "4K (2160p)"};
} // namespace

NewProjectDialog::NewProjectDialog(int shape, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("New Project"));
    setModal(true);
    setMinimumWidth(460);

    m_name = new QLineEdit;
    m_name->setPlaceholderText(tr("Project name"));
    // A free default name: "Project_01", "Project_02", ...
    QDir root(Settings.projectsFolder());
    for (int i = 1; i < 1000; ++i) {
        const QString candidate = QStringLiteral("Project_%1").arg(i, 2, 10, QChar('0'));
        if (!root.exists(candidate)) {
            m_name->setText(candidate);
            break;
        }
    }
    m_name->selectAll();

    m_folder = new QLineEdit(QDir::toNativeSeparators(Settings.projectsFolder()));
    auto browse = new QToolButton;
    browse->setIcon(QIcon::fromTheme("document-open"));
    browse->setToolTip(tr("Choose the folder for projects"));
    connect(browse, &QToolButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this,
                                                              tr("Projects folder"),
                                                              m_folder->text(),
                                                              Util::getFileDialogOptions()
                                                                  | QFileDialog::ShowDirsOnly);
        if (!dir.isEmpty())
            m_folder->setText(QDir::toNativeSeparators(dir));
    });
    auto folderRow = new QHBoxLayout;
    folderRow->setContentsMargins(0, 0, 0, 0);
    folderRow->addWidget(m_folder, 1);
    folderRow->addWidget(browse);

    m_shape = new QComboBox;
    for (const auto &s : kShapes)
        m_shape->addItem(tr(s.label));
    m_shape->setCurrentIndex(qBound(0, shape, 3));

    m_resolution = new QComboBox;
    for (auto name : kResolutionNames)
        m_resolution->addItem(QString::fromLatin1(name));
    m_resolution->setCurrentIndex(1);

    m_fps = new QComboBox;
    for (int f : {24, 25, 30, 50, 60})
        m_fps->addItem(QStringLiteral("%1 fps").arg(f), f);
    m_fps->setCurrentIndex(m_fps->findData(shape == Landscape16x9 ? 60 : 30));

    m_summary = new QLabel;
    m_summary->setStyleSheet("color: #b8b8c0;");

    auto form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->addRow(tr("Name"), m_name);
    form->addRow(tr("Location"), folderRow);
    form->addRow(tr("Aspect ratio"), m_shape);
    form->addRow(tr("Resolution"), m_resolution);
    form->addRow(tr("Frame rate"), m_fps);
    form->addRow(QString(), m_summary);

    auto create = new QPushButton(tr("Create"));
    create->setDefault(true);
    create->setObjectName("pattistudioPrimaryButton");
    create->setStyleSheet("QPushButton#pattistudioPrimaryButton { background: #c8102e;"
                          " color: white; border: 1px solid #e01f3d; border-radius: 6px;"
                          " padding: 6px 22px; font-weight: bold; }"
                          " QPushButton#pattistudioPrimaryButton:hover { background: #e01f3d; }");
    auto cancel = new QPushButton(tr("Cancel"));
    connect(create, &QPushButton::clicked, this, [this]() {
        if (createProject())
            accept();
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    auto buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(create);
    buttons->addWidget(cancel);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->addLayout(form);
    layout->addSpacing(8);
    layout->addLayout(buttons);

    for (auto combo : {m_shape, m_resolution, m_fps})
        connect(combo, &QComboBox::currentIndexChanged, this, &NewProjectDialog::updateSummary);
    updateSummary();
}

QSize NewProjectDialog::frameSize() const
{
    const auto &s = kShapes[qBound(0, m_shape->currentIndex(), 3)];
    const int shortSide = kShortSides[qBound(0, m_resolution->currentIndex(), 3)];
    int w, h;
    if (s.num >= s.den) {
        h = shortSide;
        w = shortSide * s.num / s.den;
    } else {
        w = shortSide;
        h = shortSide * s.den / s.num;
    }
    return QSize(Util::coerceMultiple(w), Util::coerceMultiple(h));
}

void NewProjectDialog::updateSummary()
{
    const QSize size = frameSize();
    m_summary->setText(
        tr("%1 x %2 pixels, %3").arg(size.width()).arg(size.height()).arg(m_fps->currentText()));
}

bool NewProjectDialog::createProject()
{
    QString name = m_name->text().trimmed();
    if (name.endsWith(".mlt"))
        name.chop(4);
    static const QRegularExpression invalid(QStringLiteral("[<>:\"/\\\\|?*]"));
    if (name.isEmpty() || name.contains(invalid)) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("Enter a name without these characters: < > : \" / \\ | ? *"));
        return false;
    }
    QDir dir(m_folder->text());
    if (!dir.exists() && !dir.mkpath(".")) {
        QMessageBox::warning(this, windowTitle(), tr("The folder cannot be created."));
        return false;
    }
    if (dir.exists(name + "/" + name + ".mlt")) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("There is already a project with that name.\n"
                                "Try again with a different name."));
        return false;
    }
    if (!dir.mkpath(name) || !dir.cd(name)) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("Unable to create folder %1\n"
                                "Perhaps you do not have permission.")
                                 .arg(QDir::toNativeSeparators(dir.filePath(name))));
        return false;
    }
    const QString fileName = dir.filePath(name + ".mlt");
    if (Util::warnIfNotWritable(fileName, this, windowTitle()))
        return false;

    // The video mode as a custom profile, so it is also in Settings > Video Mode.
    const QSize size = frameSize();
    const int fps = m_fps->currentData().toInt();
    const auto &s = kShapes[qBound(0, m_shape->currentIndex(), 3)];
    QDir profiles(Settings.appDataLocation());
    profiles.mkpath("profiles");
    profiles.cd("profiles");
    const QString profileName = QStringLiteral("Patti'studio %1x%2 %3 fps")
                                    .arg(size.width())
                                    .arg(size.height())
                                    .arg(fps);
    const QString profilePath = profiles.filePath(profileName);
    Mlt::Properties p;
    p.set("description", profileName.toUtf8().constData());
    p.set("width", size.width());
    p.set("height", size.height());
    p.set("sample_aspect_num", 1);
    p.set("sample_aspect_den", 1);
    p.set("display_aspect_num", s.num);
    p.set("display_aspect_den", s.den);
    p.set("progressive", 1);
    p.set("colorspace", 709);
    p.set("frame_rate_num", fps);
    p.set("frame_rate_den", 1);
    p.save(profilePath.toUtf8().constData());

    Settings.setProjectsFolder(m_folder->text());
    MAIN.newProject(fileName, true);
    Settings.setPlayerProfile(profilePath);
    MAIN.setProfile(profilePath);
    LOG_INFO() << "new project" << fileName << size << fps;
    return true;
}
