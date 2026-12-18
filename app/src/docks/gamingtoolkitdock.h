/*
 * Copyright (c) 2026 Patti'studio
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

#ifndef GAMINGTOOLKITDOCK_H
#define GAMINGTOOLKITDOCK_H

#include <QDockWidget>
#include <QPixmap>

#include <functional>

class QVBoxLayout;

// Patti'studio Gaming Toolkit (owner spec 2026-12-18): templates and visual
// tools for gaming videos. Each card adds real, editable timeline parts;
// their settings are in Effect Controls (the Inspector) and on the player.
class GamingToolkitDock : public QDockWidget
{
    Q_OBJECT

public:
    explicit GamingToolkitDock(QWidget *parent = nullptr);

    struct Tool
    {
        QString id;
        QString section; ///< "templates" or "tools"
        QString title;
        QString description;
        QString icon;
        std::function<void()> run;
    };
    /// A small drawn preview of a tool (no image files needed).
    static QPixmap preview(const QString &id, const QSize &size, qreal dpr);

signals:
    void statusMessage(const QString &message);

private:
    void build();
    QList<Tool> tools();
    QWidget *card(const Tool &tool);

    QVBoxLayout *m_layout{nullptr};
};

#endif // GAMINGTOOLKITDOCK_H
