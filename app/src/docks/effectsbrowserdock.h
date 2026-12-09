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

#ifndef EFFECTSBROWSERDOCK_H
#define EFFECTSBROWSERDOCK_H

#include <QDockWidget>
#include <QTemporaryDir>
#include <memory>
#include <QList>
#include <QPoint>

class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QToolButton;
class QStackedWidget;
class QTimer;
class FilterController;
class QmlMetadata;
class QMovie;
class QProcess;


// Patti'studio (owner request 2026-12-09): the "Effects" panel of the left
// rail. Only effects, sorted by kind (Light & Color, Blur, Frame & Crop,
// Particles & Noise, ...), plus audio effects and the Stickers library
// (emojis, sounds, text, transitions, graphics) in the same panel. Drag an
// effect onto a timeline clip, or double-click it to add it to the selected
// clip.
class EffectsBrowserDock : public QDockWidget
{
    Q_OBJECT
public:
    EffectsBrowserDock(FilterController *filters, QDockWidget *stickers, QWidget *parent = nullptr);

    void showStickers();
    void showEffects();
    void focusSearch();

signals:
    void statusMessage(const QString &message);

protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Entry
    {
        QString id;
        QString name;
        QString category;
        QString keywords;
    };

    void rebuild();
    void refreshList();
    void applyItem(QTreeWidgetItem *item);
    void showPage(bool stickers);
    void startDrag();
    void requestPreview();
    static QString categoryFor(const QmlMetadata *meta);
    static QStringList categories();

    QToolButton *m_effectsButton{nullptr};
    QToolButton *m_stickersButton{nullptr};
    QLineEdit *m_search{nullptr};
    QStackedWidget *m_stack{nullptr};
    QTreeWidget *m_list{nullptr};
    QLabel *m_hint{nullptr};
    QLabel *m_preview{nullptr};
    QTimer *m_previewTimer{nullptr};
    int m_previewGeneration{0};
    FilterController *m_filters{nullptr};
    QDockWidget *m_stickers{nullptr};
    QTimer *m_rebuildTimer{nullptr};
    QList<Entry> m_entries;
    QPoint m_dragStart;
    QMovie *m_previewMovie{nullptr};
    QProcess *m_previewProcess{nullptr};
    std::unique_ptr<QTemporaryDir> m_previewDir;
    QStringList m_overlays;
};

#endif // EFFECTSBROWSERDOCK_H
