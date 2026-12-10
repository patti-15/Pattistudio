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

#include "effectsbrowserdock.h"
#include "elementsdock.h"

#include "Logger.h"
#include "controllers/filtercontroller.h"
#include "models/attachedfiltersmodel.h"
#include "models/metadatamodel.h"
#include "qmltypes/qmlmetadata.h"
#include "mltcontroller.h"
#include "settings.h"

#include <QFile>
#include <QHash>
#include <QProcess>
#include <QTemporaryDir>
#include <QUrl>
#include <QPixmap>
#include <QDir>
#include <QFileInfo>
#include <QMovie>

#include <QApplication>
#include <algorithm>
#include <QDrag>
#include <QLabel>
#include <QLineEdit>
#include <QHeaderView>
#include <QKeyEvent>
#include <QTreeWidget>
#include <QMimeData>
#include <QMouseEvent>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>

static const char *kFilterMime = "application/x-pattistudio-filter";
static const int kIdRole = Qt::UserRole + 1;
// Overlay elements (fire, smoke, sparks, ...): the item holds the file path.
static const int kOverlayRole = Qt::UserRole + 2;

// Kind of effect by words in its name or keywords (English metadata).
// The first matching rule wins, so the specific kinds come first.
struct CategoryRule
{
    const char *category;
    QStringList words;
};

static const QList<CategoryRule> &rules()
{
    static const QList<CategoryRule> list{
        // Patti'studio one-click motion effects (punch zoom, shake, flash, ...).
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Trending: Zoom, Shake & Flash"), {"pattistudio"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Text & Titles"),
         {"text", "title", "timer", "subtitle", "typewriter", "counter"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Particles & Noise"),
         {"noise", "grain", "dust", "scratch", "particle", "glitch", "scan line", "ntsc", "old film",
          "nervous", "choppy", "trails", "vhs", "tv ", "static", "dither", "snow"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Light & Glow"),
         {"glow", "light", "flare", "bloom", "exposure", "shine", "vignette", "spot"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Color"),
         {"color", "colour", "brightness", "contrast", "saturat", "hue", "white balance", "level",
          "curve", "gamma", "lut", "vibrance", "sepia", "gradient map", "lift", "grade",
          "temperature", "threshold", "invert", "posterize", "grayscale", "greyscale", "tint",
          "channel"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Blur & Sharpen"),
         {"blur", "sharpen", "sharp", "soften", "denoise", "reduce noise", "deband", "focus",
          "smooth"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Frame & Crop"),
         {"crop", "frame", "border", "pad", "size", "position", "rotate", "mirror", "flip",
          "reframe", "corner pin", "letterbox", "aspect", "3d", "perspective", "zoom", "scale"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Masks & Keying"),
         {"mask", "key", "chroma", "alpha", "matte", "remover", "blend"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Stylize & Distort"),
         {"distort", "wave", "warp", "lens", "fisheye", "kaleidoscope", "mosaic", "pixel",
          "cartoon", "emboss", "edge", "outline", "sketch", "charcoal", "shadow", "reflect",
          "twirl", "bulge", "sphere", "halftone", "dance", "vertigo", "shake"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Motion & Time"),
         {"speed", "motion", "track", "stabiliz", "time", "reverse", "fade", "freeze", "strobe"}},
        {QT_TRANSLATE_NOOP("EffectsBrowserDock", "Visualizers"),
         {"visualiz", "spectrum", "waveform", "scope"}},
    };
    return list;
}

QStringList EffectsBrowserDock::categories()
{
    QStringList result;
    // Patti'studio filter sets first: game combos and highlights, then the
    // user's own saved presets.
    result << tr("Game Combos & Highlights") << tr("Game Text & Cards") << tr("My Presets");
    for (const auto &rule : rules())
        result << tr(rule.category);
    result << tr("Other") << tr("Audio");
    return result;
}

QString EffectsBrowserDock::categoryFor(const QmlMetadata *meta)
{
    if (meta->type() == QmlMetadata::FilterSet) {
        static const QStringList textTemplates{"Kill Card", "Text Callout", "Damage Number",
                                               "Match Card", "Name Tag", "Lower Third",
                                               "Caption", "Title Center"};
        if (!meta->name().startsWith(QLatin1String("Patti'studio ")))
            return tr("My Presets");
        return textTemplates.contains(meta->name().mid(13)) ? tr("Game Text & Cards")
                                                            : tr("Game Combos & Highlights");
    }
    if (meta->isAudio())
        return tr("Audio");
    const QString text = (meta->name() + ' ' + meta->keywords() + ' ' + meta->mlt_service())
                             .toLower();
    for (const auto &rule : rules()) {
        for (const auto &word : rule.words) {
            if (text.contains(word))
                return tr(rule.category);
        }
    }
    return tr("Other");
}

EffectsBrowserDock::EffectsBrowserDock(FilterController *filters,
                                       QDockWidget *stickers,
                                       QWidget *parent)
    : QDockWidget(tr("Effects"), parent)
    , m_filters(filters)
    , m_stickers(stickers)
{
    setObjectName("effectsBrowserDock");
    toggleViewAction()->setText(tr("Effects Library"));
    auto content = new QWidget(this);
    auto layout = new QVBoxLayout(content);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    // Effects | Stickers, a two-part switch on top.
    auto switchRow = new QHBoxLayout;
    switchRow->setSpacing(0);
    auto makeSwitch = [content](const QString &text) {
        auto button = new QToolButton(content);
        button->setText(text);
        button->setCheckable(true);
        button->setAutoExclusive(true);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setStyleSheet(
            "QToolButton { background: #222226; color: #c8c8d0; border: 1px solid #34343a;"
            " padding: 4px 8px; font-size: 12px; }"
            " QToolButton:hover { background: #2c2c31; }"
            " QToolButton:checked { background: #c8102e; color: white; border-color: #e01f3d; }");
        return button;
    };
    m_effectsButton = makeSwitch(tr("Effects"));
    m_stickersButton = makeSwitch(tr("Stickers"));
    switchRow->addWidget(m_effectsButton);
    switchRow->addWidget(m_stickersButton);
    layout->addLayout(switchRow);
    connect(m_effectsButton, &QToolButton::clicked, this, [this]() { showPage(false); });
    connect(m_stickersButton, &QToolButton::clicked, this, [this]() { showPage(true); });
    m_stickersButton->setEnabled(m_stickers != nullptr);

    m_search = new QLineEdit(content);
    m_search->setPlaceholderText(tr("Search effects (Enter adds the first one)"));
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    connect(m_search, &QLineEdit::textChanged, this, [this]() { refreshList(); });
    layout->addWidget(m_search);

    m_stack = new QStackedWidget(content);
    auto listPage = new QWidget(m_stack);
    auto listLayout = new QVBoxLayout(listPage);
    listLayout->setContentsMargins(0, 0, 0, 0);
    m_list = new QTreeWidget(listPage);
    m_list->setObjectName("effectsBrowserList");
    m_list->setHeaderHidden(true);
    m_list->setColumnCount(1);
    m_list->setIndentation(14);
    m_list->setUniformRowHeights(true);
    m_list->setAnimated(false);
    m_list->setStyleSheet("QTreeWidget#effectsBrowserList { border: none; background: transparent; }"
                          " QTreeWidget#effectsBrowserList::item { padding: 3px 2px; }"
                          " QTreeWidget#effectsBrowserList::item:hover { background: #26262b; }"
                          " QTreeWidget#effectsBrowserList::item:selected { background: #3a1018;"
                          " color: white; }");
    m_list->viewport()->installEventFilter(this);
    // Preview of the selected effect on the current monitor frame (owner
    // request: see an effect before using it).
    m_preview = new QLabel(listPage);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumHeight(170);
    m_preview->setMaximumHeight(340);
    m_preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_preview->setStyleSheet("background: #0e0e10; border: 1px solid #2a2a30; border-radius: 4px;"
                             " color: #8a8a92; font-size: 11px;");
    m_preview->setText(tr("Select an effect to preview it on the current frame"));
    m_preview->setWordWrap(true);
    listLayout->addWidget(m_preview);
    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(250);
    connect(m_previewTimer, &QTimer::timeout, this, &EffectsBrowserDock::requestPreview);
    connect(m_list, &QTreeWidget::currentItemChanged, m_previewTimer, qOverload<>(&QTimer::start));
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        applyItem(item);
    });
    listLayout->addWidget(m_list, 1);
    m_hint = new QLabel(tr("Drag an effect onto a clip in the timeline, or select a clip and "
                           "double-click an effect."),
                        listPage);
    m_hint->setWordWrap(true);
    m_hint->setStyleSheet("color: #8a8a92; font-size: 11px;");
    listLayout->addWidget(m_hint);
    m_stack->addWidget(listPage);
    if (m_stickers) {
        // The Stickers library lives inside this panel; its own title bar is
        // not needed.
        m_stickers->setParent(m_stack);
        m_stickers->setFeatures(QDockWidget::NoDockWidgetFeatures);
        m_stickers->setTitleBarWidget(new QWidget(m_stickers));
        m_stack->addWidget(m_stickers);
    }
    layout->addWidget(m_stack, 1);
    setWidget(content);

    m_rebuildTimer = new QTimer(this);
    m_rebuildTimer->setSingleShot(true);
    m_rebuildTimer->setInterval(200);
    connect(m_rebuildTimer, &QTimer::timeout, this, &EffectsBrowserDock::rebuild);
    auto model = m_filters->metadataModel();
    connect(model, &QAbstractItemModel::rowsInserted, m_rebuildTimer, qOverload<>(&QTimer::start));
    connect(model, &QAbstractItemModel::modelReset, m_rebuildTimer, qOverload<>(&QTimer::start));

    showPage(false);
}

void EffectsBrowserDock::showEvent(QShowEvent *event)
{
    QDockWidget::showEvent(event);
    if (m_entries.isEmpty())
        rebuild();
}

void EffectsBrowserDock::focusSearch()
{
    if (m_search->isVisible()) {
        m_search->setFocus(Qt::OtherFocusReason);
        m_search->selectAll();
    }
}

void EffectsBrowserDock::rebuild()
{
    m_entries.clear();
    m_overlays.clear();
    const QDir overlays(ElementsDock::overlaysDir());
    for (const auto &name : overlays.entryList({"*.json"}, QDir::Files, QDir::Name))
        m_overlays << overlays.filePath(name);
    auto model = m_filters->metadataModel();
    QSet<QString> seen;
    for (int i = 0; i < model->sourceRowCount(); ++i) {
        const QmlMetadata *meta = model->getFromSource(i);
        if (meta && meta->type() == QmlMetadata::FilterSet) {
            // Filter sets (combined presets): shown without the "Patti'studio " prefix.
            const QString id = meta->uniqueId();
            if (id.isEmpty() || seen.contains(id))
                continue;
            seen.insert(id);
            QString name = meta->name();
            if (name.startsWith(QLatin1String("Patti'studio ")))
                name = name.mid(13);
            m_entries.append({id, name, categoryFor(meta), meta->keywords().toLower()});
            continue;
        }
        if (!meta || (meta->type() != QmlMetadata::Filter && meta->type() != QmlMetadata::Link)
            || meta->isHidden()
            || meta->isDeprecated() || meta->isOutputOnly() || meta->isTrackOnly())
            continue;
        if (Settings.playerGPU() ? !meta->isGpuCompatible() : meta->needsGPU())
            continue;
        const QString id = meta->uniqueId();
        if (id.isEmpty() || seen.contains(id))
            continue;
        seen.insert(id);
        m_entries.append({id, meta->name(), categoryFor(meta), meta->keywords().toLower()});
    }
    std::sort(m_entries.begin(), m_entries.end(), [](const Entry &a, const Entry &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    LOG_INFO() << "effects browser:" << m_entries.size() << "effects";
    refreshList();
}

void EffectsBrowserDock::showPage(bool stickers)
{
    stickers = stickers && m_stickers;
    (stickers ? m_stickersButton : m_effectsButton)->setChecked(true);
    m_stack->setCurrentIndex(stickers ? 1 : 0);
    m_search->setVisible(!stickers);
}

void EffectsBrowserDock::showStickers()
{
    showPage(true);
}

void EffectsBrowserDock::showEffects()
{
    showPage(false);
}

void EffectsBrowserDock::refreshList()
{
    m_list->clear();
    const QString search = m_search->text().trimmed().toLower();
    auto addEffect = [this](QTreeWidgetItem *parent, const Entry &entry) {
        auto item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_list);
        item->setText(0, entry.name);
        item->setToolTip(0, entry.category);
        item->setData(0, kIdRole, entry.id);
    };
    auto addOverlay = [this](QTreeWidgetItem *parent, const QString &path, const QString &suffix) {
        auto item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_list);
        item->setText(0, QFileInfo(path).completeBaseName() + suffix);
        item->setToolTip(0, tr("Full-frame overlay: drag it onto the timeline above your video"));
        item->setData(0, kOverlayRole, path);
    };
    if (!search.isEmpty()) {
        // Search: one flat list of matches, best first (name starts with it).
        // Video effects before audio effects; audio ones are marked.
        QList<const Entry *> found[4];
        const QString audio = tr("Audio");
        for (const auto &entry : std::as_const(m_entries)) {
            const QString name = entry.name.toLower();
            const int group = entry.category == audio ? 2 : 0;
            if (name.startsWith(search))
                found[group] << &entry;
            else if (name.contains(search) || entry.keywords.contains(search))
                found[group + 1] << &entry;
        }
        // The keyers go before Chroma Hold (owner report: searching "chroma"
        // and pressing Enter added Chroma Hold, which does not key anything).
        static const QStringList preferred{"frei0r.bluescreen0r", "frei0r.select0r"};
        for (auto &list : found)
            std::stable_sort(list.begin(), list.end(), [](const Entry *x, const Entry *y) {
                const int px = preferred.indexOf(x->id), py = preferred.indexOf(y->id);
                return (px < 0 ? 99 : px) < (py < 0 ? 99 : py);
            });
        for (const auto &list : found) {
            for (auto entry : list) {
                addEffect(nullptr, *entry);
                if (entry->category == audio) {
                    auto item = m_list->topLevelItem(m_list->topLevelItemCount() - 1);
                    item->setText(0, tr("%1 (audio)").arg(entry->name));
                }
            }
        }
        int topCount = 0;
        for (const auto &path : std::as_const(m_overlays)) {
            if (QFileInfo(path).completeBaseName().toLower().contains(search)) {
                addOverlay(nullptr, path, tr(" (overlay)"));
                // Names that start with the search go to the top, in A-Z order.
                if (QFileInfo(path).completeBaseName().toLower().startsWith(search))
                    m_list->insertTopLevelItem(topCount++, m_list->takeTopLevelItem(
                                                               m_list->topLevelItemCount() - 1));
            }
        }
        if (m_list->topLevelItemCount() > 0)
            m_list->setCurrentItem(m_list->topLevelItem(0));
        return;
    }
    // Fire, smoke, sparks and other particle overlays first: they are not
    // filters but full-frame animations placed above the video.
    if (!m_overlays.isEmpty()) {
        auto folder = new QTreeWidgetItem(m_list);
        folder->setFlags(Qt::ItemIsEnabled);
        QFont font = folder->font(0);
        font.setBold(true);
        folder->setFont(0, font);
        for (const auto &path : std::as_const(m_overlays))
            addOverlay(folder, path, QString());
        folder->setText(0, QStringLiteral("%1  (%2)")
                               .arg(tr("Fire, Smoke & Particles"))
                               .arg(folder->childCount()));
    }
    // Folders by kind, like the effects bin in Premiere.
    for (const auto &category : categories()) {
        QTreeWidgetItem *folder = nullptr;
        for (const auto &entry : std::as_const(m_entries)) {
            if (entry.category != category)
                continue;
            if (!folder) {
                folder = new QTreeWidgetItem(m_list);
                folder->setFlags(Qt::ItemIsEnabled);
                QFont font = folder->font(0);
                font.setBold(true);
                folder->setFont(0, font);
            }
            addEffect(folder, entry);
        }
        if (folder)
            folder->setText(0, QStringLiteral("%1  (%2)").arg(category).arg(folder->childCount()));
    }
}

void EffectsBrowserDock::applyItem(QTreeWidgetItem *item)
{
    if (item && !item->data(0, kOverlayRole).toString().isEmpty()) {
        if (auto elements = qobject_cast<ElementsDock *>(m_stickers)) {
            elements->openOverlay(item->data(0, kOverlayRole).toString());
            emit statusMessage(tr("%1 opened in the player: drag it onto a track above your video")
                                   .arg(item->text(0)));
        }
        return;
    }
    if (!item || item->data(0, kIdRole).toString().isEmpty())
        return;
    auto attached = m_filters->attachedModel();
    if (!attached->isProducerSelected()) {
        emit statusMessage(tr("Select a clip first, or drag the effect onto a clip."));
        return;
    }
    if (attached->addById(item->data(0, kIdRole).toString()) >= 0)
        emit statusMessage(tr("%1 added").arg(item->text(0)));
}

bool EffectsBrowserDock::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        auto key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            applyItem(m_list->currentItem());
            return true;
        }
        if (key == Qt::Key_Down) {
            m_list->setFocus();
            return true;
        }
    } else if (watched == m_list->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton)
                m_dragStart = me->pos();
        } else if (event->type() == QEvent::MouseMove) {
            auto me = static_cast<QMouseEvent *>(event);
            if ((me->buttons() & Qt::LeftButton) && !m_dragStart.isNull()
                && (me->pos() - m_dragStart).manhattanLength()
                       >= QApplication::startDragDistance()) {
                startDrag();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_dragStart = QPoint();
        }
    }
    return QDockWidget::eventFilter(watched, event);
}

void EffectsBrowserDock::startDrag()
{
    auto item = m_list->itemAt(m_dragStart);
    m_dragStart = QPoint();
    if (item && !item->data(0, kOverlayRole).toString().isEmpty()) {
        auto elements = qobject_cast<ElementsDock *>(m_stickers);
        auto mime = elements ? elements->overlayMimeData(item->data(0, kOverlayRole).toString())
                             : nullptr;
        if (mime) {
            auto drag = new QDrag(m_list);
            drag->setMimeData(mime);
            drag->exec(Qt::CopyAction);
        }
        return;
    }
    if (!item || item->data(0, kIdRole).toString().isEmpty())
        return;
    auto mime = new QMimeData;
    mime->setData(kFilterMime, item->data(0, kIdRole).toString().toUtf8());
    auto drag = new QDrag(m_list);
    drag->setMimeData(mime);
    drag->exec(Qt::CopyAction);
}

// A still frame that shows what a Patti'studio motion effect does. Their real
// settings are keyframes written by their panel, so the bare filter would show
// nothing useful.
static QStringList previewProperties(const QString &id)
{
    static const QStringList affine{"transition.fill=1", "transition.distort=0",
                                    "transition.valign=middle", "transition.halign=center",
                                    "background=color:#00000000"};
    static const QHash<QString, QStringList> map{
        {"pattistudioPunchZoom", affine + QStringList{"transition.rect=-8.75%/-8.75%:117.5%x117.5%"}},
        {"pattistudioPulseZoom", affine + QStringList{"transition.rect=-6.25%/-6.25%:112.5%x112.5%"}},
        {"pattistudioBeatLoop", affine + QStringList{"transition.rect=-3%/-3%:106%x106%"}},
        {"pattistudioZoomOut", affine + QStringList{"transition.rect=-10%/-10%:120%x120%"}},
        {"pattistudioSlowZoom", affine + QStringList{"transition.rect=-6.25%/-6.25%:112.5%x112.5%"}},
        {"pattistudioShake", affine + QStringList{"transition.rect=-2%/-5%:106%x106%",
                                                  "transition.fix_rotate_x=1.5"}},
        {"pattistudioImpact", affine + QStringList{"transition.rect=0%/-9%:106%x106%",
                                                   "transition.fix_rotate_x=-2"}},
        {"pattistudioSpinIn", affine + QStringList{"transition.rect=12.5%/12.5%:75%x75%",
                                                   "transition.fix_rotate_x=-45"}},
        {"pattistudioSwing", affine + QStringList{"transition.rect=-3%/-3%:106%x106%",
                                                  "transition.fix_rotate_x=3"}},
        {"pattistudioFlashIn", {"level=2.5"}},
        {"pattistudioFlashOut", {"level=2.5"}},
        {"pattistudioBlurIn", {"1=0.99", "0=0.4"}},
        {"pattistudioBlurOut", {"1=0.99", "0=0.4"}},
        {"pattistudioBars", {"rect=0 12% 100% 76%", "color=#ff000000", "radius=0"}},
    };
    return map.value(id);
}

void EffectsBrowserDock::requestPreview()
{
    const int generation = ++m_previewGeneration;
    auto item = m_list->currentItem();
    if (m_previewMovie) {
        m_preview->clear();
        m_previewMovie->stop();
        m_previewMovie->deleteLater();
        m_previewMovie = nullptr;
    }
    const QString overlay = item ? item->data(0, kOverlayRole).toString() : QString();
    if (!overlay.isEmpty()) {
        // Animated thumbnail of the overlay, on a dark background.
        const QString webp = QFileInfo(overlay).dir().filePath(QFileInfo(overlay).completeBaseName()
                                                               + ".webp");
        m_preview->setPixmap(QPixmap());
        m_previewMovie = new QMovie(webp, QByteArray(), this);
        if (m_previewMovie->isValid()) {
            m_previewMovie->setScaledSize(QSize(m_preview->maximumHeight() * 16 / 9 - 8,
                                                m_preview->maximumHeight() - 8)
                                              .boundedTo(QSize(m_preview->width() - 4,
                                                               (m_preview->width() - 4) * 9 / 16)));
            m_preview->setMovie(m_previewMovie);
            m_previewMovie->start();
        } else {
            m_preview->setText(tr("Overlay: drag it onto the timeline above your video."));
        }
        return;
    }
    const QString id = item ? item->data(0, kIdRole).toString() : QString();
    if (id.isEmpty()) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("Select an effect to preview it on the current frame"));
        return;
    }
    QmlMetadata *meta = m_filters->metadata(id);
    if (!meta)
        return;
    if (meta->isAudio()) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("%1 is an audio effect: add it and play to hear it.").arg(meta->name()));
        return;
    }
    if (meta->type() == QmlMetadata::Link) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("%1 changes the timing of the clip: add it and play to see it.")
                               .arg(meta->name()));
        return;
    }
    if (meta->type() == QmlMetadata::FilterSet) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(
            tr("A preset made of several effects: select a clip and double-click it. Combos such "
               "as Critical Hit play at the playhead, so put it on the hit first."));
        return;
    }
    if (!MLT.producer() || !MLT.producer()->is_valid()) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("Open a clip or project to preview effects."));
        return;
    }
    // Render in a separate melt process: some effects can crash or hang the
    // engine, and the app must not go down with them (owner report). It also
    // keeps the preview work off the app's own engine and threads.
    if (m_previewProcess) {
        m_previewProcess->disconnect(this);
        m_previewProcess->kill();
        m_previewProcess->deleteLater();
        m_previewProcess = nullptr;
    }
    if (!m_previewDir)
        m_previewDir.reset(new QTemporaryDir);
    if (!m_previewDir->isValid()) {
        m_preview->setText(tr("No preview for this effect."));
        return;
    }
    const QString xmlPath = m_previewDir->filePath("preview.mlt");
    const QString pngPath = m_previewDir->filePath(QStringLiteral("preview-%1.png").arg(generation));
    {
        QFile file(xmlPath);
        if (!file.open(QIODevice::WriteOnly)) {
            m_preview->setText(tr("No preview for this effect."));
            return;
        }
        file.write(MLT.XML().toUtf8());
    }
    const int position = MLT.producer()->position();
    const int width = 640;
    const int height = qMax(2, qRound(640.0 * MLT.profile().height() / qMax(1, MLT.profile().width())))
                       & ~1;
#if defined(Q_OS_UNIX) && !defined(Q_OS_MAC)
    const QFileInfo melt(qApp->applicationDirPath(), "melt-7");
#else
    const QFileInfo melt(qApp->applicationDirPath(), "melt");
#endif
    // melt must use the project's profile, or in= counts frames at another
    // frame rate and the preview shows the wrong moment.
    const QString profilePath = m_previewDir->filePath("preview.profile");
    {
        auto &p = MLT.profile();
        QFile file(profilePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            file.write(QStringLiteral("description=preview\nframe_rate_num=%1\nframe_rate_den=%2\n"
                                      "width=%3\nheight=%4\nprogressive=%5\n"
                                      "sample_aspect_num=%6\nsample_aspect_den=%7\n"
                                      "display_aspect_num=%8\ndisplay_aspect_den=%9\n"
                                      "colorspace=%10\n")
                           .arg(p.frame_rate_num())
                           .arg(p.frame_rate_den())
                           .arg(p.width())
                           .arg(p.height())
                           .arg(p.progressive())
                           .arg(p.sample_aspect_num())
                           .arg(p.sample_aspect_den())
                           .arg(p.display_aspect_num())
                           .arg(p.display_aspect_den())
                           .arg(p.colorspace())
                           .toUtf8());
        }
    }
    QStringList args;
    args << "-silent" << "-profile" << profilePath << "xml:" + QUrl::toPercentEncoding(xmlPath)
         << QStringLiteral("in=%1").arg(position) << QStringLiteral("out=%1").arg(position)
         << "-attach" << meta->mlt_service() << previewProperties(id)
         << "-consumer" << "avformat:" + pngPath << "vcodec=png"
         << QStringLiteral("width=%1").arg(width) << QStringLiteral("height=%1").arg(height);
    m_preview->setText(tr("Rendering preview..."));
    auto process = new QProcess(this);
    m_previewProcess = process;
#ifdef Q_OS_WIN
    process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= 0x08000000; // CREATE_NO_WINDOW
    });
#endif
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::finished, this, [this, process, pngPath, generation]() {
        process->deleteLater();
        if (m_previewProcess == process)
            m_previewProcess = nullptr;
        if (generation != m_previewGeneration)
            return; // another effect was selected meanwhile
        QImage image(pngPath);
        QFile::remove(pngPath);
        if (image.isNull()) {
            m_preview->setText(tr("No preview for this effect."));
            return;
        }
        const QSize box(m_preview->width() - 4, m_preview->height() - 4);
        m_preview->setPixmap(QPixmap::fromImage(image).scaled(box, Qt::KeepAspectRatio,
                                                              Qt::SmoothTransformation));
    });
    // Give up on effects that take too long for a preview.
    QTimer::singleShot(8000, process, [process]() { process->kill(); });
    process->start(melt.absoluteFilePath(), args);
}
