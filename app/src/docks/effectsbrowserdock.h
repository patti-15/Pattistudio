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

#include "transitionpreview.h" // Patti'studio: bounded preview loop
#include <QDockWidget>
#include <QSet>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <memory>
#include <QList>
#include <QPoint>
#include <QHash>
#include <QPixmap>

class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QListWidget;
class QListWidgetItem;
class QScrollArea;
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
    void repeatLastPick();
    /// Patti'studio: the last used hit effect or sound on every marker inside
    /// the selected clip (beat sync: Mark Beats, then this).
    void repeatLastPickOnMarkers();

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

    // One thing in the library: an effect, a full-frame overlay, a
    // transition style or a sound effect.
    struct Pick
    {
        QString effect;
        QString overlay;
        QString transition;
        QString sound;
        QString name;
        QString templ; ///< Patti'studio: a template with its own editor, e.g. "statcard"
        bool isEmpty() const
        {
            return effect.isEmpty() && overlay.isEmpty() && transition.isEmpty() && sound.isEmpty()
                   && templ.isEmpty();
        }
    };

    void rebuild();
    void refreshList();
    void applyItem(QTreeWidgetItem *item);
    void applyPick(const Pick &pick);
    void addOutline(const Pick &pick);
    static QString frameKey(const Pick &pick);
    bool addLogoWithEffect(const Pick &pick);
    bool isFrameLayer(const QPoint &clip) const;
    void dragPick(const Pick &pick, QWidget *source);
    static QString pickKey(const Pick &pick);
    Pick pickFromKey(const QString &key) const;
    void rememberPick(const Pick &pick);
    static Pick pickOf(const QTreeWidgetItem *item);
    static Pick pickOf(const QListWidgetItem *item);
    void selectSection(const QString &section);
    void refreshGrid();
    QListWidgetItem *addCard(const Pick &pick);
    QPixmap cardIcon(const Pick &pick);
    QPixmap cardArt(const Pick &pick);
    void toggleFavorite(QListWidgetItem *item); // Patti'studio: keyboard and menu
    void startHover(QListWidgetItem *item);
    void stopHover();
    void showHoverFrame();
    void startTrial(const Pick &pick);
    void endTrial(bool keep);
    void showLargePreview(const Pick &pick);
    QPixmap transitionFrame(const QString &style, double t);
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
    QWidget *m_speedRow{nullptr}; ///< cut transition speed, Transitions only
    QLabel *m_preview{nullptr};
    QTimer *m_previewTimer{nullptr};
    FilterController *m_filters{nullptr};
    QDockWidget *m_stickers{nullptr};
    QTimer *m_rebuildTimer{nullptr};
    QList<Entry> m_entries;
    QPoint m_dragStart;
    QMovie *m_previewMovie{nullptr};
    QStringList m_overlays;
    QStringList m_sounds;
    QSet<QString> m_favorites; ///< pick keys, see pickKey()

    // CapCut-style cards: sections on top, a grid of thumbnails below.
    // Hovering a card plays its preview, clicking tries it in the player.
    QWidget *m_chipsRow{nullptr};
    QList<QToolButton *> m_chips;
    QString m_section;
    QStackedWidget *m_views{nullptr};
    QListWidget *m_grid{nullptr};
    QListWidgetItem *m_hoverItem{nullptr};
    QTimer *m_hoverTimer{nullptr};
    int m_hoverFrame{0};
    QMovie *m_hoverMovie{nullptr};
    TransitionPreview m_transitionPreview;
    QWidget *m_trialBar{nullptr};
    QLabel *m_trialLabel{nullptr};
    int m_trialIndex{-1};
    int m_trialBefore{-1}; ///< undo index before the try
    Pick m_trial;
    bool m_trialBusy{false};
    QTimer *m_trialTimer{nullptr}; ///< takes an unkept trial back
    QElapsedTimer m_trialClock;    ///< time since the try was added
    QPoint m_gridDragStart;
};

#endif // EFFECTSBROWSERDOCK_H
