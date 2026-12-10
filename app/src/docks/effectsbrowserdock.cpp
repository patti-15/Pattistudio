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
#include "qmltypes/qmlapplication.h"
#include "mltcontroller.h"
#include "settings.h"
#include "mainwindow.h"
#include "player.h"
#include "docks/timelinedock.h"
#include "models/multitrackmodel.h"

#include <QFile>
#include <QHash>
#include <QProcess>
#include <QTemporaryDir>
#include <QUrl>
#include <QPixmap>
#include <QDir>
#include <QFileInfo>
#include <QMovie>
#include <QImageReader>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QUndoStack>
#include <QGridLayout>
#include <QPushButton>
#include <QtMath>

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
// Transitions: the style id. Sound effects: the file path.
static const int kTransitionRole = Qt::UserRole + 3;
static const int kSoundRole = Qt::UserRole + 4;
static const QSize kCardIcon(100, 56);

static QStringList sections()
{
    return {QObject::tr("Essentials"), QObject::tr("Trending"), QObject::tr("Transitions"),
            QObject::tr("Looks"),      QObject::tr("Sound FX"),  QObject::tr("Particles"),
            QObject::tr("Game"),       QObject::tr("All effects")};
}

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
    result << tr("Looks & Styles") << tr("Game Combos & Highlights") << tr("Game Text & Cards")
           << tr("My Presets");
    for (const auto &rule : rules())
        result << tr(rule.category);
    result << tr("Other") << tr("Audio");
    return result;
}

QString EffectsBrowserDock::categoryFor(const QmlMetadata *meta)
{
    if (meta->type() == QmlMetadata::FilterSet) {
        static const QStringList looks{"Cinematic Film", "VHS Retro", "Dreamy Glow",
                                       "Neon Night", "Glitch Burst", "Black & White Film",
                                       "Strobe", "Glitch", "RGB Split", "Glow", "Vignette"};
        static const QStringList textTemplates{"Kill Card", "Text Callout", "Damage Number",
                                               "Match Card", "Name Tag", "Lower Third",
                                               "Caption", "Title Center"};
        if (!meta->name().startsWith(QLatin1String("Patti'studio ")))
            return tr("My Presets");
        if (looks.contains(meta->name().mid(13)))
            return tr("Looks & Styles");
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
    m_preview->setMinimumHeight(110);
    m_preview->setMaximumHeight(170);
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
    // Sections, like the effect tabs in CapCut: Essentials first.
    m_chipsRow = new QWidget(listPage);
    auto chipsLayout = new QGridLayout(m_chipsRow);
    chipsLayout->setContentsMargins(0, 0, 0, 0);
    chipsLayout->setSpacing(4);
    int chipIndex = 0;
    for (const auto &section : sections()) {
        auto chip = new QToolButton(m_chipsRow);
        chip->setText(section);
        chip->setCheckable(true);
        chip->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        chip->setStyleSheet(
            "QToolButton { background: #1c1c20; color: #c8c8d0; border: 1px solid #303036;"
            " border-radius: 10px; padding: 3px 6px; font-size: 11px; }"
            " QToolButton:hover { background: #2a2a30; }"
            " QToolButton:checked { background: #f0f0f4; color: #111114; border-color: #f0f0f4; }");
        connect(chip, &QToolButton::clicked, this, [this, section]() { selectSection(section); });
        chipsLayout->addWidget(chip, chipIndex / 3, chipIndex % 3);
        m_chips << chip;
        ++chipIndex;
    }
    listLayout->insertWidget(0, m_chipsRow);

    m_grid = new QListWidget(listPage);
    m_grid->setObjectName("effectsBrowserGrid");
    m_grid->setViewMode(QListView::IconMode);
    m_grid->setMovement(QListView::Static);
    m_grid->setResizeMode(QListView::Adjust);
    // Always show the scroll bar: in icon mode with Adjust, a scroll bar that
    // comes and goes can relayout the grid forever.
    m_grid->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    m_grid->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_grid->setIconSize(kCardIcon);
    m_grid->setWordWrap(true);
    m_grid->setSpacing(4);
    m_grid->setUniformItemSizes(true);
    m_grid->setMouseTracking(true);
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_grid->setStyleSheet(
        "QListWidget#effectsBrowserGrid { border: none; background: transparent; }"
        " QListWidget#effectsBrowserGrid::item { color: #c8c8d0; border-radius: 6px; padding: 2px; }"
        " QListWidget#effectsBrowserGrid::item:hover { background: #26262b; }"
        " QListWidget#effectsBrowserGrid::item:selected { background: #3a1018; color: white; }");
    m_grid->viewport()->installEventFilter(this);
    connect(m_grid, &QListWidget::itemEntered, this, &EffectsBrowserDock::startHover);
    connect(m_grid, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        startTrial(pickOf(item));
    });
    connect(m_grid, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        applyPick(pickOf(item));
    });
    m_hoverTimer = new QTimer(this);
    m_hoverTimer->setInterval(42);
    connect(m_hoverTimer, &QTimer::timeout, this, &EffectsBrowserDock::showHoverFrame);

    m_views = new QStackedWidget(listPage);
    m_views->addWidget(m_grid);
    m_views->addWidget(m_list);
    listLayout->addWidget(m_views, 1);

    // Shown while an effect is being tried on the clip.
    m_trialBar = new QWidget(listPage);
    m_trialBar->setStyleSheet("background: #2a1016; border-radius: 4px;");
    auto trialLayout = new QHBoxLayout(m_trialBar);
    trialLayout->setContentsMargins(6, 4, 6, 4);
    m_trialLabel = new QLabel(m_trialBar);
    m_trialLabel->setStyleSheet("color: white; background: transparent;");
    trialLayout->addWidget(m_trialLabel, 1);
    auto keep = new QPushButton(tr("Keep"), m_trialBar);
    keep->setStyleSheet("QPushButton { background: #c8102e; color: white; border: none;"
                        " padding: 3px 12px; border-radius: 3px; }");
    auto remove = new QPushButton(tr("Remove"), m_trialBar);
    trialLayout->addWidget(keep);
    trialLayout->addWidget(remove);
    connect(keep, &QPushButton::clicked, this, [this]() { endTrial(true); });
    connect(remove, &QPushButton::clicked, this, [this]() { endTrial(false); });
    m_trialBar->hide();
    listLayout->addWidget(m_trialBar);
    // Any other edit keeps the effect being tried.
    connect(MAIN.undoStack(), &QUndoStack::indexChanged, this, [this](int index) {
        if (!m_trialBusy && m_trialIndex >= 0 && index != m_trialIndex) {
            m_trialIndex = -1;
            m_trial = Pick();
            m_trialBar->hide();
        }
    });

    m_hint = new QLabel(tr("Hover a card to see it, click to try it on the selected clip, "
                           "double-click or drag it to add it."),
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

    m_section = sections().first();
    if (!m_chips.isEmpty())
        m_chips.first()->setChecked(true);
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
    m_sounds.clear();
    const QDir sounds(ElementsDock::soundsDir());
    for (const auto &name :
         sounds.entryList({"*.flac", "*.wav", "*.mp3", "*.ogg"}, QDir::Files, QDir::Name))
        m_sounds << sounds.filePath(name);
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
        m_views->setCurrentWidget(m_grid);
        m_preview->hide();
        refreshGrid();
        return;
    }
    if (m_section != tr("All effects")) {
        // The cards preview themselves; the big preview is for the list.
        m_views->setCurrentWidget(m_grid);
        m_preview->hide();
        refreshGrid();
        return;
    }
    stopHover();
    m_views->setCurrentWidget(m_list);
    m_preview->show();
    auto addFolder = [this](const QString &name) {
        auto folder = new QTreeWidgetItem(m_list);
        folder->setFlags(Qt::ItemIsEnabled);
        QFont font = folder->font(0);
        font.setBold(true);
        folder->setFont(0, font);
        folder->setText(0, name);
        return folder;
    };
    {
        auto folder = addFolder(QString());
        for (const auto &style : TimelineDock::transitionStyles()) {
            auto item = new QTreeWidgetItem(folder);
            item->setText(0, style.second);
            item->setToolTip(0, tr("Put the playhead on a cut and double-click"));
            item->setData(0, kTransitionRole, style.first);
        }
        folder->setText(0, QStringLiteral("%1  (%2)").arg(tr("Transitions")).arg(folder->childCount()));
    }
    if (!m_sounds.isEmpty()) {
        auto folder = addFolder(QString());
        for (const auto &path : std::as_const(m_sounds)) {
            auto item = new QTreeWidgetItem(folder);
            item->setText(0, QFileInfo(path).completeBaseName());
            item->setToolTip(0, tr("Double-click adds it at the playhead; drag it onto the timeline"));
            item->setData(0, kSoundRole, path);
        }
        folder->setText(0, QStringLiteral("%1  (%2)").arg(tr("Sound Effects")).arg(folder->childCount()));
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
    applyPick(pickOf(item));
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
    } else if (m_grid && watched == m_grid->viewport()) {
        if (event->type() == QEvent::Leave) {
            stopHover();
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton)
                m_gridDragStart = me->pos();
        } else if (event->type() == QEvent::MouseMove) {
            auto me = static_cast<QMouseEvent *>(event);
            if ((me->buttons() & Qt::LeftButton) && !m_gridDragStart.isNull()
                && (me->pos() - m_gridDragStart).manhattanLength()
                       >= QApplication::startDragDistance()) {
                auto item = m_grid->itemAt(m_gridDragStart);
                m_gridDragStart = QPoint();
                stopHover();
                dragPick(pickOf(item), m_grid);
                return true;
            }
            if (!m_grid->itemAt(me->pos()))
                stopHover();
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_gridDragStart = QPoint();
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
    dragPick(pickOf(item), m_list);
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

// ---------------------------------------------------------------------------
// Patti'studio: CapCut-style cards (owner request 2026-12-10). Sections on
// top, a grid of thumbnails below. Hover plays the card's preview, a click
// tries the effect on the selected clip in the player (Keep / Remove), a
// double-click or a drag adds it for good.
// ---------------------------------------------------------------------------


// The few things the owner uses most, on top of the library.
static const QStringList kEssentialOverlays{"Rain", "Snow", "Bokeh Lights", "Light Leak",
                                            "Fire", "Sparks Burst"};
static const QStringList kEssentialEffects{"pattistudioBeatLoop", "pattistudioBeatSync", "crop",
                                           "basic3d", "pattistudioPunchZoom", "pattistudioShake"};
static const QStringList kEssentialTransitions{"zoomin", "whipleft", "flash", "glitch"};
// Short-form trends (CapCut help pages 2026: zoom and shake hits, beat sync,
// velocity / speed ramps, glitch and RGB split, flash, cinematic bars).
static const QStringList kTrendingEffects{"pattistudioBeatSync", "pattistudioBeatLoop",
                                          "pattistudioPunchZoom", "pattistudioPulseZoom",
                                          "pattistudioImpact", "pattistudioShake",
                                          "pattistudioSpeedRamp", "pattistudioFreezeReplay",
                                          "pattistudioZoomFocus", "pattistudioFlashIn",
                                          "pattistudioSpinIn", "pattistudioSwing",
                                          "pattistudioSlowZoom", "pattistudioBars",
                                          "pattistudioBlurIn", "frei0r.glitch0r",
                                          "frei0r.rgbsplit0r"};


// Keyframes over 24 frames that show how a motion effect moves, for the hover
// animation. Positions are frames of the preview, not of a clip.
static QStringList previewAnimation(const QString &id)
{
    static const QStringList affine{"transition.fill=1", "transition.distort=0",
                                    "transition.valign=middle", "transition.halign=center",
                                    "background=color:#00000000"};
    auto r = [](double zoom, double dx = 0.0, double dy = 0.0) {
        const double w = 100.0 * zoom;
        return QStringLiteral("%1%/%2%:%3%x%3%")
            .arg(-(w - 100.0) / 2.0 + dx, 0, 'f', 2)
            .arg(-(w - 100.0) / 2.0 + dy, 0, 'f', 2)
            .arg(w, 0, 'f', 2);
    };
    auto shake = [&r](double amp, bool decay) {
        QStringList keys;
        for (int f = 0; f <= 23; f += 2) {
            const double a = amp * (decay ? 1.0 - f / 24.0 : 1.0);
            const double jx = qSin(f * 12.9898 + 78.233) * 43758.5453;
            const double jy = qSin(f * 12.9898 + 156.466) * 43758.5453;
            keys << QStringLiteral("%1=%2").arg(f).arg(
                r(1.0 + amp / 50.0, a * (2 * (jx - qFloor(jx)) - 1), a * (2 * (jy - qFloor(jy)) - 1)));
        }
        return "transition.rect=" + keys.join(';');
    };
    if (id == "pattistudioPunchZoom")
        return affine + QStringList{"transition.rect=0h=" + r(1) + ";8=" + r(1.2)};
    if (id == "pattistudioPulseZoom" || id == "pattistudioBeatLoop" || id == "pattistudioBeatSync")
        return affine
               + QStringList{"transition.rect=0q=" + r(1.14) + ";8=" + r(1) + ";11=" + r(1)
                             + ";12q=" + r(1.14) + ";20=" + r(1) + ";23=" + r(1)};
    if (id == "pattistudioZoomOut")
        return affine + QStringList{"transition.rect=0h=" + r(1.3) + ";14=" + r(1)};
    if (id == "pattistudioSlowZoom")
        return affine + QStringList{"transition.rect=0=" + r(1) + ";23=" + r(1.15)};
    if (id == "pattistudioShake")
        return affine + QStringList{shake(3.0, false)};
    if (id == "pattistudioImpact")
        return affine + QStringList{shake(6.0, true)};
    if (id == "pattistudioSpinIn")
        return affine
               + QStringList{"transition.rect=0h=" + r(0.5) + ";14=" + r(1),
                             "transition.fix_rotate_x=0h=-180;14=0"};
    if (id == "pattistudioSwing")
        return affine
               + QStringList{"transition.rect=" + r(1.12), "transition.fix_rotate_x=0c=4;12c=-4;23=4"};
    if (id == "pattistudioFlashIn")
        return {"level=0e=3.5;12=1"};
    if (id == "pattistudioFlashOut")
        return {"level=0=1;11d=1;23=3.5"};
    if (id == "pattistudioBlurIn")
        return {"1=0.99", "0=0e=0.6;14=0"};
    if (id == "pattistudioBlurOut")
        return {"1=0.99", "0=0=0;9d=0;23=0.6"};
    if (id == "pattistudioBars")
        return {"rect=0h=0 0 100% 100%;12=0 12% 100% 76%", "color=#ff000000", "radius=0"};
    return {};
}

EffectsBrowserDock::Pick EffectsBrowserDock::pickOf(const QTreeWidgetItem *item)
{
    Pick pick;
    if (!item)
        return pick;
    pick.effect = item->data(0, kIdRole).toString();
    pick.overlay = item->data(0, kOverlayRole).toString();
    pick.transition = item->data(0, kTransitionRole).toString();
    pick.sound = item->data(0, kSoundRole).toString();
    pick.name = item->text(0);
    return pick;
}

EffectsBrowserDock::Pick EffectsBrowserDock::pickOf(const QListWidgetItem *item)
{
    Pick pick;
    if (!item)
        return pick;
    pick.effect = item->data(kIdRole).toString();
    pick.overlay = item->data(kOverlayRole).toString();
    pick.transition = item->data(kTransitionRole).toString();
    pick.sound = item->data(kSoundRole).toString();
    pick.name = item->text();
    return pick;
}

void EffectsBrowserDock::selectSection(const QString &section)
{
    m_section = section;
    for (auto chip : std::as_const(m_chips))
        chip->setChecked(chip->text() == section);
    m_search->blockSignals(true);
    m_search->clear();
    m_search->blockSignals(false);
    refreshList();
}

QPixmap EffectsBrowserDock::cardIcon(const Pick &pick)
{
    QPixmap pixmap(kCardIcon * devicePixelRatioF());
    pixmap.setDevicePixelRatio(devicePixelRatioF());
    pixmap.fill(QColor("#141418"));
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF box(QPointF(0, 0), QSizeF(kCardIcon));
    if (!pick.overlay.isEmpty()) {
        const QString webp = QFileInfo(pick.overlay)
                                 .dir()
                                 .filePath(QFileInfo(pick.overlay).completeBaseName() + ".webp");
        QImageReader reader(webp);
        reader.setScaledSize(kCardIcon * devicePixelRatioF());
        const QImage image = reader.read();
        if (!image.isNull())
            p.drawImage(box, image);
    } else if (!pick.sound.isEmpty()) {
        // A waveform drawn from the name, so every sound looks a bit different.
        QLinearGradient g(box.topLeft(), box.bottomRight());
        g.setColorAt(0, QColor("#2a1a3a"));
        g.setColorAt(1, QColor("#16222e"));
        p.fillRect(box, g);
        p.setPen(QPen(QColor("#e0b0ff"), 2));
        const uint seed = qHash(pick.sound);
        for (int i = 0; i < 22; ++i) {
            const double v = qAbs(qSin((seed % 97) * 0.37 + i * 0.9)) * (1.0 - qAbs(i - 8) / 24.0);
            const double h = 6 + v * 36;
            const double x = 12 + i * 4.2;
            p.drawLine(QPointF(x, box.center().y() - h / 2), QPointF(x, box.center().y() + h / 2));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 200));
        QPolygonF play;
        play << QPointF(box.right() - 22, box.bottom() - 20) << QPointF(box.right() - 22, box.bottom() - 8)
             << QPointF(box.right() - 12, box.bottom() - 14);
        p.drawPolygon(play);
    } else if (!pick.transition.isEmpty()) {
        p.end();
        return transitionFrame(pick.transition, 0.45);
    } else if (!pick.effect.isEmpty() && m_thumbs.contains(pick.effect)) {
        p.drawPixmap(box.toRect(), m_thumbs.value(pick.effect));
    } else {
        // Not rendered (yet): the effect's initials on a dark card.
        QLinearGradient g(box.topLeft(), box.bottomRight());
        g.setColorAt(0, QColor("#3a1018"));
        g.setColorAt(1, QColor("#1a1a22"));
        p.fillRect(box, g);
        p.setPen(QColor("#f0f0f4"));
        QFont font = p.font();
        font.setBold(true);
        font.setPixelSize(18);
        p.setFont(font);
        QString initials;
        for (const auto &word : pick.name.split(QRegularExpression("[\\s:]+"), Qt::SkipEmptyParts))
            if (initials.size() < 2 && word.at(0).isLetterOrNumber())
                initials += word.at(0).toUpper();
        p.drawText(box, Qt::AlignCenter, initials);
    }
    return pixmap;
}

// Two shots, A (the current frame or a warm card) and B (a cool card),
// painted at progress t of a transition style.
QPixmap EffectsBrowserDock::transitionFrame(const QString &style, double t)
{
    const qreal dpr = devicePixelRatioF();
    QPixmap out(kCardIcon * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::black);
    const QRectF box(QPointF(0, 0), QSizeF(kCardIcon));
    auto shot = [&](bool b) {
        QPixmap pm(kCardIcon * dpr);
        pm.setDevicePixelRatio(dpr);
        QPainter q(&pm);
        q.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(box.topLeft(), box.bottomRight());
        g.setColorAt(0, b ? QColor("#1e88e5") : QColor("#c8102e"));
        g.setColorAt(1, b ? QColor("#00bfa5") : QColor("#ff8f00"));
        q.fillRect(box, g);
        if (!b && !m_baseFrame.isEmpty()) {
            QImage image(m_baseFrame);
            if (!image.isNull())
                q.drawImage(box, image);
        }
        q.setPen(QColor(255, 255, 255, 220));
        QFont font = q.font();
        font.setBold(true);
        font.setPixelSize(22);
        q.setFont(font);
        q.drawText(box.adjusted(6, 0, 0, -4), Qt::AlignLeft | Qt::AlignBottom, b ? "B" : "A");
        return pm;
    };
    const QPixmap a = shot(false), b = shot(true);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::Antialiasing);
    const bool first = t < 0.5;
    const double u = first ? t * 2.0 : (t - 0.5) * 2.0; // 0..1 within each half
    const double inA = u * u * u;                       // speeds up into the cut
    const double outB = 1.0 - qPow(1.0 - u, 3.0);       // slows down after it
    auto drawScaled = [&](const QPixmap &pm, double zoom, double angle, QPointF shift) {
        p.save();
        p.translate(box.center() + shift);
        p.rotate(angle);
        p.scale(zoom, zoom);
        p.translate(-box.center());
        p.drawPixmap(box, pm, QRectF(QPointF(0, 0), QSizeF(pm.size())));
        p.restore();
    };
    const double w = box.width(), h = box.height();
    if (style == "dissolve") {
        p.drawPixmap(box, a, QRectF(a.rect()));
        p.setOpacity(t);
        p.drawPixmap(box, b, QRectF(b.rect()));
    } else if (style == "dip" || style == "flash") {
        p.drawPixmap(box, first ? a : b, QRectF(a.rect()));
        p.setOpacity(first ? inA : 1.0 - outB);
        p.fillRect(box, style == "flash" ? Qt::white : Qt::black);
    } else if (style == "zoomin" || style == "zoomout" || style == "blur") {
        double zoom = 1.0;
        if (style == "zoomin")
            zoom = first ? 1.0 + 0.8 * inA : 1.6 - 0.6 * outB;
        else if (style == "zoomout")
            zoom = first ? 1.0 : 2.0 - outB;
        drawScaled(first ? a : b, zoom, 0.0, QPointF());
        p.setOpacity(0.35 * (first ? inA : 1.0 - outB));
        drawScaled(first ? a : b, zoom * 1.08, 0.0, QPointF()); // a hint of blur
    } else if (style == "spin") {
        const double angle = first ? 90.0 * inA : -90.0 * (1.0 - outB);
        const double zoom = first ? 1.0 + 1.6 * u : 2.6 - 1.6 * u;
        drawScaled(first ? a : b, zoom, angle, QPointF());
    } else if (style == "whipleft" || style == "whipright" || style == "slideup") {
        const double sign = style == "whipright" ? 1.0 : -1.0;
        const bool vertical = style == "slideup";
        const double d = first ? inA : -(1.0 - outB);
        const QPointF shift = vertical ? QPointF(0, -d * h) : QPointF(sign * d * w, 0);
        drawScaled(first ? a : b, 1.0, 0.0, shift);
        drawScaled(first ? b : a, 1.0, 0.0,
                   shift + (vertical ? QPointF(0, first ? h : -h) : QPointF(first ? -sign * w : sign * w, 0)));
    } else if (style == "shake" || style == "glitch") {
        const double amp = first ? inA : 1.0 - outB;
        const int step = int(t * 24);
        const double jx = qSin(step * 12.9898 + 78.233) * 43758.5453;
        const double r = 2 * (jx - qFloor(jx)) - 1;
        if (style == "shake") {
            drawScaled(first ? a : b, 1.12, 0.0, QPointF(r * 6 * amp, -r * 4 * amp));
            if (!first) {
                p.setOpacity(0.6 * amp);
                p.fillRect(box, Qt::white);
            }
        } else {
            drawScaled(first ? a : b, 1.0, 0.0, QPointF(r * 8 * amp, 0));
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            p.setOpacity(0.5 * amp);
            drawScaled(first ? a : b, 1.0, 0.0, QPointF(-r * 10 * amp, 0));
        }
    } else {
        // Wipes: B revealed through a growing shape.
        p.drawPixmap(box, a, QRectF(a.rect()));
        QPainterPath path;
        if (style == "wipeleft")
            path.addRect(QRectF(0, 0, w * t, h));
        else if (style == "wipedown")
            path.addRect(QRectF(0, 0, w, h * t));
        else if (style == "barndoor")
            path.addRect(QRectF(w / 2 * (1 - t), 0, w * t, h));
        else if (style == "iris")
            path.addEllipse(box.center(), w * 0.65 * t, w * 0.65 * t);
        else if (style == "clock") {
            path.moveTo(box.center());
            path.arcTo(QRectF(box.center() - QPointF(w, w), QSizeF(2 * w, 2 * w)), 90, -360 * t);
            path.closeSubpath();
        } else { // diagonal
            QPolygonF poly;
            poly << QPointF(0, 0) << QPointF((w + h) * t, 0) << QPointF(0, (w + h) * t);
            path.addPolygon(poly);
        }
        p.setClipPath(path);
        p.drawPixmap(box, b, QRectF(b.rect()));
    }
    return out;
}

QListWidgetItem *EffectsBrowserDock::addCard(const Pick &pick)
{
    auto item = new QListWidgetItem(m_grid);
    item->setText(pick.name);
    item->setToolTip(pick.name);
    item->setData(kIdRole, pick.effect);
    item->setData(kOverlayRole, pick.overlay);
    item->setData(kTransitionRole, pick.transition);
    item->setData(kSoundRole, pick.sound);
    item->setIcon(QIcon(cardIcon(pick)));
    item->setSizeHint(QSize(kCardIcon.width() + 8, kCardIcon.height() + 30));
    return item;
}

void EffectsBrowserDock::refreshGrid()
{
    stopHover();
    m_grid->clear();
    const QString search = m_search->text().trimmed().toLower();
    auto effectPick = [this](const QString &id) {
        Pick pick;
        for (const auto &entry : std::as_const(m_entries)) {
            if (entry.id == id) {
                pick.effect = id;
                pick.name = entry.name;
                break;
            }
        }
        return pick;
    };
    auto overlayPick = [](const QString &path) {
        Pick pick;
        pick.overlay = path;
        pick.name = QFileInfo(path).completeBaseName();
        return pick;
    };
    auto soundPick = [](const QString &path) {
        Pick pick;
        pick.sound = path;
        pick.name = QFileInfo(path).completeBaseName();
        return pick;
    };
    QList<Pick> picks;
    const auto styles = TimelineDock::transitionStyles();
    if (!search.isEmpty()) {
        // Search results as cards: effects (best first), overlays,
        // transitions and sounds whose names match.
        for (int i = 0; i < m_list->topLevelItemCount(); ++i)
            picks << pickOf(m_list->topLevelItem(i));
        for (const auto &style : styles)
            if (style.second.toLower().contains(search) || style.first.contains(search)
                || QStringLiteral("transition").startsWith(search))
                picks << Pick{{}, {}, style.first, {}, style.second};
        for (const auto &path : std::as_const(m_sounds))
            if (QFileInfo(path).completeBaseName().toLower().contains(search))
                picks << soundPick(path);
    } else if (m_section == tr("Essentials")) {
        for (const auto &path : std::as_const(m_overlays))
            if (kEssentialOverlays.contains(QFileInfo(path).completeBaseName()))
                picks << overlayPick(path);
        for (const auto &id : kEssentialEffects)
            picks << effectPick(id);
        for (const auto &style : styles)
            if (kEssentialTransitions.contains(style.first))
                picks << Pick{{}, {}, style.first, {}, style.second};
    } else if (m_section == tr("Trending")) {
        for (const auto &id : kTrendingEffects)
            picks << effectPick(id);
        for (const auto &entry : std::as_const(m_entries))
            if (entry.category == tr("Looks & Styles"))
                picks << effectPick(entry.id);
    } else if (m_section == tr("Looks")) {
        for (const auto &entry : std::as_const(m_entries))
            if (entry.category == tr("Looks & Styles"))
                picks << effectPick(entry.id);
    } else if (m_section == tr("Transitions")) {
        for (const auto &style : styles)
            picks << Pick{{}, {}, style.first, {}, style.second};
    } else if (m_section == tr("Sound FX")) {
        for (const auto &path : std::as_const(m_sounds))
            picks << soundPick(path);
    } else if (m_section == tr("Particles")) {
        for (const auto &path : std::as_const(m_overlays))
            picks << overlayPick(path);
    } else if (m_section == tr("Game")) {
        for (const auto &entry : std::as_const(m_entries))
            if (entry.category == tr("Game Combos & Highlights")
                || entry.category == tr("Game Text & Cards") || entry.category == tr("My Presets"))
                picks << effectPick(entry.id);
    }
    for (const auto &pick : std::as_const(picks))
        if (!pick.isEmpty())
            addCard(pick);
    if (m_grid->count() > 0)
        m_grid->setCurrentRow(0, QItemSelectionModel::NoUpdate);
    renderBaseFrame();
}

// melt next to the app, as for the single-frame preview.
static QString meltPath()
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MAC)
    return QFileInfo(qApp->applicationDirPath(), "melt-7").absoluteFilePath();
#else
    return QFileInfo(qApp->applicationDirPath(), "melt").absoluteFilePath();
#endif
}

static void hideConsole(QProcess *process)
{
#ifdef Q_OS_WIN
    // No window, and below normal priority: previews must never slow the app
    // or the machine.
    process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= 0x08000000 | 0x00004000; // CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS
    });
#else
    Q_UNUSED(process)
#endif
}

static QString xmlEscape(const QString &text)
{
    return text.toHtmlEscaped();
}

// A preview "clip": the base frame as an image with one effect attached.
static QString imageProducerXml(const QString &image, int frames, const QString &service,
                                const QStringList &properties, const QString &filtersXml = QString())
{
    QString xml = QStringLiteral("<producer in=\"0\" out=\"%1\"><property name=\"resource\">%2"
                                 "</property><property name=\"length\">%3</property>")
                      .arg(frames - 1)
                      .arg(xmlEscape(image))
                      .arg(frames + 1);
    if (!service.isEmpty()) {
        xml += QStringLiteral("<filter mlt_service=\"%1\">").arg(xmlEscape(service));
        for (const auto &property : properties) {
            const int eq = property.indexOf('=');
            if (eq > 0)
                xml += QStringLiteral("<property name=\"%1\">%2</property>")
                           .arg(xmlEscape(property.left(eq)), xmlEscape(property.mid(eq + 1)));
        }
        xml += "</filter>";
    }
    return xml + filtersXml + "</producer>";
}

// The <filter> elements of a filter set file (a preset of several effects),
// for its card picture and hover animation.
static QString filterSetFiltersXml(const QmlMetadata *meta)
{
    if (!meta || meta->type() != QmlMetadata::FilterSet)
        return QString();
    QStringList dirs;
    auto dir = QmlApplication::dataDir();
    if (dir.cd("shotcut") && dir.cd("filter-sets"))
        dirs << dir.path();
    dir = QDir(Settings.appDataLocation());
    if (dir.cd("filter-sets"))
        dirs << dir.path();
    for (const auto &path : std::as_const(dirs)) {
        for (const auto &file : {meta->name(), QString::fromUtf8(QUrl::toPercentEncoding(meta->name()))}) {
            QFile f(QDir(path).filePath(file));
            if (!f.open(QIODevice::ReadOnly))
                continue;
            const QString xml = QString::fromUtf8(f.readAll());
            QString filters;
            QRegularExpression re("<filter[ >].*?</filter>",
                                  QRegularExpression::DotMatchesEverythingOption);
            auto it = re.globalMatch(xml);
            while (it.hasNext())
                filters += it.next().captured(0);
            // The set's filters run to the end of the preview clip.
            filters.replace(QRegularExpression(" out=\"[^\"]*\""), QString());
            return filters;
        }
    }
    return QString();
}

static QString previewProfileXml()
{
    const int height = qRound(216.0 * MLT.profile().height() / qMax(1, MLT.profile().width())) & ~1;
    return QStringLiteral("<profile width=\"384\" height=\"%1\" frame_rate_num=\"24\" "
                          "frame_rate_den=\"1\" sample_aspect_num=\"1\" sample_aspect_den=\"1\" "
                          "display_aspect_num=\"384\" display_aspect_den=\"%1\" progressive=\"1\" "
                          "colorspace=\"709\"/>")
        .arg(qMax(2, height));
}

void EffectsBrowserDock::renderBaseFrame()
{
    if (!m_previewDir)
        m_previewDir.reset(new QTemporaryDir);
    if (!m_previewDir->isValid())
        return;
    // The effects are shown on the frame under the playhead; without a
    // project, on a drawn sample.
    const bool hasVideo = MLT.producer() && MLT.producer()->is_valid();
    const QString key = hasVideo ? QStringLiteral("%1:%2")
                                       .arg(quintptr(MLT.producer()->get_producer()))
                                       .arg(MLT.producer()->position())
                                 : QStringLiteral("sample");
    if (key == m_baseKey && (!m_baseFrame.isEmpty() || m_baseProcess)) {
        renderThumbnails();
        return;
    }
    if (m_baseProcess) {
        // One render at a time; the newest frame is rendered when it ends.
        m_basePending = true;
        return;
    }
    m_baseKey = key;
    m_thumbs.clear();
    m_anims.clear();
    const QString path = m_previewDir->filePath(QStringLiteral("base-%1.png").arg(qHash(key)));
    if (!hasVideo) {
        QImage image(384, 216, QImage::Format_RGB32);
        QPainter p(&image);
        QLinearGradient g(0, 0, 384, 216);
        g.setColorAt(0, QColor("#2b5876"));
        g.setColorAt(1, QColor("#c8102e"));
        p.fillRect(image.rect(), g);
        p.setPen(QColor(255, 255, 255, 230));
        QFont font = p.font();
        font.setBold(true);
        font.setPixelSize(40);
        p.setFont(font);
        p.drawText(image.rect(), Qt::AlignCenter, "Patti'studio");
        p.end();
        image.save(path);
        m_baseFrame = path;
        renderThumbnails();
        return;
    }
    const QString xmlPath = m_previewDir->filePath("base.mlt");
    {
        QFile file(xmlPath);
        if (!file.open(QIODevice::WriteOnly))
            return;
        file.write(MLT.XML().toUtf8());
    }
    const int position = MLT.producer()->position();
    const int height = qMax(2, qRound(384.0 * MLT.profile().height() / qMax(1, MLT.profile().width())) & ~1);
    auto process = new QProcess(this);
    m_baseProcess = process;
    hideConsole(process);
    connect(process, &QProcess::finished, this, [this, process, path, key]() {
        process->deleteLater();
        m_baseProcess = nullptr;
        if (m_basePending) {
            m_basePending = false;
            m_baseKey.clear();
            renderBaseFrame();
            return;
        }
        if (key != m_baseKey)
            return;
        m_baseFrame = QFileInfo::exists(path) ? path : QString();
        renderThumbnails();
        // Transitions show A on the new frame.
        for (int i = 0; i < m_grid->count(); ++i) {
            auto item = m_grid->item(i);
            if (!item->data(kTransitionRole).toString().isEmpty())
                item->setIcon(QIcon(cardIcon(pickOf(item))));
        }
    });
    QTimer::singleShot(8000, process, [process]() { process->kill(); });
    process->start(meltPath(),
                   {"-silent", "xml:" + QUrl::toPercentEncoding(xmlPath),
                    QStringLiteral("in=%1").arg(position), QStringLiteral("out=%1").arg(position),
                    "-consumer", "avformat:" + path, "vcodec=png", "terminate_on_pause=1", "width=384",
                    QStringLiteral("height=%1").arg(height)});
}

// Effects whose card picture is rendered (the rest show their initials).
static bool hasSafeThumbnail(const QString &id, const QmlMetadata *meta)
{
    static const QStringList safe{"crop", "basic3d", "frei0r.glitch0r", "frei0r.rgbsplit0r",
                                  "brightness", "frei0r.glow", "vignette", "blur_gaussian",
                                  "frei0r.saturat0r", "grain", "oldfilm", "scanlines",
                                  "affineSizePosition", "affineRotate"};
    if (meta->type() == QmlMetadata::FilterSet)
        return meta->name().startsWith(QLatin1String("Patti'studio "))
               && !meta->name().contains(QLatin1String(" Voice "));
    return id.startsWith(QLatin1String("pattistudio")) || safe.contains(id);
}

void EffectsBrowserDock::renderThumbnails()
{
    if (m_baseFrame.isEmpty() || m_thumbProcess)
        return;
    // Every effect card still without a picture, in one melt run: a playlist
    // of one-frame clips, each with its effect.
    QStringList ids;
    QString playlist;
    for (int i = 0; i < m_grid->count(); ++i) {
        const QString id = m_grid->item(i)->data(kIdRole).toString();
        if (id.isEmpty() || m_thumbs.contains(id) || ids.contains(id))
            continue;
        QmlMetadata *meta = m_filters->metadata(id);
        if (!meta || meta->isAudio()
            || (meta->type() != QmlMetadata::Filter && meta->type() != QmlMetadata::FilterSet))
            continue;
        // Only effects known to render quickly get a picture: an arbitrary
        // effect with default settings can take a lot of time or memory.
        if (!hasSafeThumbnail(id, meta))
            continue;
        if (meta->type() == QmlMetadata::FilterSet && filterSetFiltersXml(meta).isEmpty())
            continue;
        ids << id;
    }
    if (ids.isEmpty())
        return;
    // A few at a time; the rest follow when these are done.
    if (ids.size() > 8)
        ids = ids.mid(0, 8);
    for (const auto &id : std::as_const(ids)) {
        QmlMetadata *meta = m_filters->metadata(id);
        if (meta->type() == QmlMetadata::FilterSet)
            playlist += imageProducerXml(m_baseFrame, 1, QString(), {}, filterSetFiltersXml(meta));
        else
            playlist += imageProducerXml(m_baseFrame, 1, meta->mlt_service(), previewProperties(id));
    }
    const QString dir = m_previewDir->filePath(QStringLiteral("thumbs-%1").arg(qHash(m_baseKey)));
    QDir(dir).removeRecursively();
    QDir().mkpath(dir);
    const QString xmlPath = dir + "/thumbs.mlt";
    {
        QFile file(xmlPath);
        if (!file.open(QIODevice::WriteOnly))
            return;
        file.write(("<mlt>" + previewProfileXml() + "<playlist id=\"p\">" + playlist
                    + "</playlist></mlt>")
                       .toUtf8());
    }
    auto process = new QProcess(this);
    m_thumbProcess = process;
    hideConsole(process);
    const QString key = m_baseKey;
    connect(process, &QProcess::finished, this, [this, process, dir, ids, key]() {
        process->deleteLater();
        m_thumbProcess = nullptr;
        if (key != m_baseKey)
            return renderThumbnails();
        for (int i = 0; i < ids.size(); ++i) {
            QPixmap pm(QStringLiteral("%1/t%2.png").arg(dir).arg(i + 1, 4, 10, QChar('0')));
            // A blank card for an effect that failed, so it is not retried.
            m_thumbs.insert(ids.at(i), pm.isNull() ? QPixmap() : pm);
        }
        for (int i = 0; i < m_grid->count(); ++i) {
            auto item = m_grid->item(i);
            const QString id = item->data(kIdRole).toString();
            if (ids.contains(id) && !m_thumbs.value(id).isNull() && item != m_hoverItem)
                item->setIcon(QIcon(cardIcon(pickOf(item))));
        }
        LOG_INFO() << "effect thumbnails:" << ids.size();
        renderThumbnails(); // cards added meanwhile
    });
    QTimer::singleShot(30000, process, [process]() { process->kill(); });
    process->start(meltPath(),
                   {"-silent", "xml:" + QUrl::toPercentEncoding(xmlPath), "-consumer",
                    "avformat:" + dir + "/t%04d.png", "vcodec=png", "terminate_on_pause=1"});
}

void EffectsBrowserDock::renderAnimation(const QString &effect)
{
    if (m_baseFrame.isEmpty() || m_anims.contains(effect))
        return;
    if (m_animProcess) {
        m_animPending = effect;
        return;
    }
    QmlMetadata *meta = m_filters->metadata(effect);
    const QStringList properties = previewAnimation(effect);
    const QString setXml = filterSetFiltersXml(meta);
    if (!meta || (properties.isEmpty() && setXml.isEmpty()))
        return;
    const QString dir = m_previewDir->filePath(
        QStringLiteral("anim-%1-%2").arg(qHash(m_baseKey)).arg(qHash(effect)));
    QDir(dir).removeRecursively();
    QDir().mkpath(dir);
    const QString xmlPath = dir + "/anim.mlt";
    {
        QFile file(xmlPath);
        if (!file.open(QIODevice::WriteOnly))
            return;
        file.write(("<mlt>" + previewProfileXml() + "<playlist id=\"p\">"
                    + (setXml.isEmpty()
                           ? imageProducerXml(m_baseFrame, 24, meta->mlt_service(), properties)
                           : imageProducerXml(m_baseFrame, 24, QString(), {}, setXml))
                    + "</playlist></mlt>")
                       .toUtf8());
    }
    auto process = new QProcess(this);
    m_animProcess = process;
    hideConsole(process);
    const QString key = m_baseKey;
    connect(process, &QProcess::finished, this, [this, process, dir, effect, key]() {
        process->deleteLater();
        m_animProcess = nullptr;
        if (key == m_baseKey) {
            QList<QPixmap> frames;
            for (int i = 1; i <= 24; ++i) {
                QPixmap pm(QStringLiteral("%1/f%2.png").arg(dir).arg(i, 4, 10, QChar('0')));
                if (!pm.isNull())
                    frames << pm;
            }
            m_anims.insert(effect, frames);
        }
        const QString next = m_animPending;
        m_animPending.clear();
        if (!next.isEmpty())
            renderAnimation(next);
    });
    QTimer::singleShot(15000, process, [process]() { process->kill(); });
    process->start(meltPath(),
                   {"-silent", "xml:" + QUrl::toPercentEncoding(xmlPath), "-consumer",
                    "avformat:" + dir + "/f%04d.png", "vcodec=png", "terminate_on_pause=1"});
}

void EffectsBrowserDock::startHover(QListWidgetItem *item)
{
    if (item == m_hoverItem)
        return;
    stopHover();
    if (!item)
        return;
    m_hoverItem = item;
    m_hoverFrame = 0;
    const Pick pick = pickOf(item);
    if (!pick.overlay.isEmpty()) {
        const QString webp = QFileInfo(pick.overlay)
                                 .dir()
                                 .filePath(QFileInfo(pick.overlay).completeBaseName() + ".webp");
        m_hoverMovie = new QMovie(webp, QByteArray(), this);
        m_hoverMovie->setScaledSize(kCardIcon);
        connect(m_hoverMovie, &QMovie::frameChanged, this, [this]() {
            if (m_hoverItem && m_hoverMovie)
                m_hoverItem->setIcon(QIcon(m_hoverMovie->currentPixmap()));
        });
        m_hoverMovie->start();
    } else {
        if (!pick.effect.isEmpty())
            renderAnimation(pick.effect);
        m_hoverTimer->start();
    }
    showLargePreview(pick);
}

void EffectsBrowserDock::stopHover()
{
    m_hoverTimer->stop();
    if (m_hoverMovie) {
        m_hoverMovie->stop();
        m_hoverMovie->deleteLater();
        m_hoverMovie = nullptr;
    }
    if (m_hoverItem)
        m_hoverItem->setIcon(QIcon(cardIcon(pickOf(m_hoverItem))));
    m_hoverItem = nullptr;
}

void EffectsBrowserDock::showHoverFrame()
{
    if (!m_hoverItem)
        return m_hoverTimer->stop();
    const Pick pick = pickOf(m_hoverItem);
    ++m_hoverFrame;
    QPixmap frame;
    if (!pick.transition.isEmpty()) {
        // 1.2 s loop: A, the transition, B, a short pause.
        const double t = qBound(0.0, ((m_hoverFrame % 36) - 6) / 24.0, 1.0);
        frame = transitionFrame(pick.transition, t);
    } else if (!pick.effect.isEmpty()) {
        const auto frames = m_anims.value(pick.effect);
        if (frames.isEmpty())
            return;
        frame = frames.at(m_hoverFrame % frames.size())
                    .scaled(kCardIcon * devicePixelRatioF(), Qt::KeepAspectRatio,
                            Qt::SmoothTransformation);
        frame.setDevicePixelRatio(devicePixelRatioF());
    } else {
        return;
    }
    m_hoverItem->setIcon(QIcon(frame));
    if (m_previewMovie == nullptr && m_preview->isVisible()) {
        const QSize box(m_preview->width() - 4, m_preview->height() - 4);
        if (!pick.transition.isEmpty()) {
            m_preview->setPixmap(frame.scaled(box * devicePixelRatioF(), Qt::KeepAspectRatio,
                                              Qt::SmoothTransformation));
        } else {
            const auto frames = m_anims.value(pick.effect);
            QPixmap big = frames.at(m_hoverFrame % frames.size())
                              .scaled(box * devicePixelRatioF(), Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation);
            big.setDevicePixelRatio(devicePixelRatioF());
            m_preview->setPixmap(big);
        }
    }
}

void EffectsBrowserDock::showLargePreview(const Pick &pick)
{
    if (m_previewMovie) {
        m_previewMovie->stop();
        m_previewMovie->deleteLater();
        m_previewMovie = nullptr;
    }
    if (!pick.overlay.isEmpty()) {
        const QString webp = QFileInfo(pick.overlay)
                                 .dir()
                                 .filePath(QFileInfo(pick.overlay).completeBaseName() + ".webp");
        m_previewMovie = new QMovie(webp, QByteArray(), this);
        const QSize box(m_preview->width() - 4, m_preview->height() - 4);
        m_previewMovie->setScaledSize(QSize(box.height() * 16 / 9, box.height()).boundedTo(
            QSize(box.width(), box.width() * 9 / 16)));
        m_preview->setMovie(m_previewMovie);
        m_previewMovie->start();
    } else if (!pick.sound.isEmpty()) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("%1\nClick to listen. Double-click adds it at the playhead.")
                               .arg(pick.name));
    } else if (!pick.transition.isEmpty()) {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("%1\nPut the playhead on a cut, then click to try it.").arg(pick.name));
    } else if (!pick.effect.isEmpty()) {
        if (m_thumbs.value(pick.effect).isNull()) {
            m_preview->setPixmap(QPixmap());
            m_preview->setText(pick.name);
        } else {
            const QSize box(m_preview->width() - 4, m_preview->height() - 4);
            QPixmap big = m_thumbs.value(pick.effect)
                              .scaled(box * devicePixelRatioF(), Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation);
            big.setDevicePixelRatio(devicePixelRatioF());
            m_preview->setPixmap(big);
        }
    }
}

// Click: try it in the player. A tried effect or transition is a normal
// undoable edit; trying another one first takes the last one back.
void EffectsBrowserDock::startTrial(const Pick &pick)
{
    if (!pick.sound.isEmpty()) {
        if (auto elements = qobject_cast<ElementsDock *>(m_stickers))
            elements->previewSound(pick.sound);
        return;
    }
    if (!pick.overlay.isEmpty()) {
        if (auto elements = qobject_cast<ElementsDock *>(m_stickers)) {
            elements->openOverlay(pick.overlay);
            emit statusMessage(tr("%1 is playing in the player: drag it onto a track above your video")
                                   .arg(pick.name));
        }
        return;
    }
    if (pick.effect.isEmpty() && pick.transition.isEmpty())
        return;
    QmlMetadata *meta = pick.effect.isEmpty() ? nullptr : m_filters->metadata(pick.effect);
    if (meta && (meta->type() == QmlMetadata::FilterSet || meta->isAudio())) {
        // Presets add sounds and audio effects need listening: no quick try.
        showLargePreview(pick);
        return;
    }
    endTrial(false);
    auto stack = MAIN.undoStack();
    const int before = stack->index();
    int start = -1;
    m_trialBusy = true;
    if (!pick.transition.isEmpty()) {
        if (!MLT.isMultitrack()) {
            m_trialBusy = false;
            emit statusMessage(tr("Transitions go between two clips in the timeline."));
            return;
        }
        const int track = MAIN.timelineDock()->currentTrack();
        const int right = MAIN.timelineDock()->nearestCut(track, MAIN.timelineDock()->position());
        if (right >= 0) {
            auto info = MAIN.timelineDock()->model()->getClipInfo(track, right);
            if (info)
                start = qMax(0, info->start - qRound(MLT.profile().fps()));
        }
        MAIN.timelineDock()->applyTransitionStyle(pick.transition);
    } else {
        auto attached = m_filters->attachedModel();
        if (!attached->isProducerSelected()) {
            m_trialBusy = false;
            emit statusMessage(tr("Select a clip first to try the effect on it."));
            return;
        }
        attached->addById(pick.effect);
        if (MLT.isMultitrack() && !MAIN.timelineDock()->selection().isEmpty()) {
            const QPoint clip = MAIN.timelineDock()->selection().first();
            auto info = MAIN.timelineDock()->model()->getClipInfo(clip.y(), clip.x());
            if (info)
                start = info->start;
        } else if (MLT.producer()) {
            start = 0;
        }
    }
    m_trialBusy = false;
    if (stack->index() == before)
        return; // nothing was added
    m_trialIndex = stack->index();
    m_trial = pick;
    m_trialLabel->setText(tr("Trying <b>%1</b>").arg(pick.name.toHtmlEscaped()));
    m_trialBar->show();
    LOG_INFO() << "effect trial" << (pick.effect.isEmpty() ? pick.transition : pick.effect);
    if (start >= 0) {
        MAIN.player()->seek(start);
        MAIN.player()->play();
    }
}

void EffectsBrowserDock::endTrial(bool keep)
{
    if (m_trialIndex < 0)
        return;
    auto stack = MAIN.undoStack();
    const int index = m_trialIndex;
    m_trialIndex = -1;
    m_trialBar->hide();
    if (!keep && stack->index() == index) {
        m_trialBusy = true;
        stack->undo();
        m_trialBusy = false;
        LOG_INFO() << "effect trial removed";
    } else if (keep) {
        emit statusMessage(tr("%1 added").arg(m_trial.name));
    }
    m_trial = Pick();
}

void EffectsBrowserDock::applyPick(const Pick &pick)
{
    if (m_trialIndex >= 0 && m_trial.effect == pick.effect && m_trial.transition == pick.transition
        && !pick.isEmpty() && (!pick.effect.isEmpty() || !pick.transition.isEmpty())) {
        endTrial(true); // double-click on the effect being tried keeps it
        return;
    }
    endTrial(false);
    if (!pick.sound.isEmpty()) {
        if (MLT.isMultitrack())
            MAIN.timelineDock()->addComboSound(pick.sound, MAIN.timelineDock()->position());
        else
            emit statusMessage(tr("Open the timeline to add sounds at the playhead."));
        return;
    }
    if (!pick.transition.isEmpty()) {
        MAIN.timelineDock()->applyTransitionStyle(pick.transition);
        return;
    }
    if (!pick.overlay.isEmpty()) {
        if (auto elements = qobject_cast<ElementsDock *>(m_stickers)) {
            elements->openOverlay(pick.overlay);
            emit statusMessage(tr("%1 opened in the player: drag it onto a track above your video")
                                   .arg(pick.name));
        }
        return;
    }
    if (pick.effect.isEmpty())
        return;
    auto attached = m_filters->attachedModel();
    if (!attached->isProducerSelected()) {
        emit statusMessage(tr("Select a clip first, or drag the effect onto a clip."));
        return;
    }
    if (attached->addById(pick.effect) >= 0)
        emit statusMessage(tr("%1 added").arg(pick.name));
}

void EffectsBrowserDock::dragPick(const Pick &pick, QWidget *source)
{
    QMimeData *mime = nullptr;
    auto elements = qobject_cast<ElementsDock *>(m_stickers);
    if (!pick.overlay.isEmpty() && elements) {
        mime = elements->overlayMimeData(pick.overlay);
    } else if (!pick.sound.isEmpty() && elements) {
        mime = elements->soundMimeData(pick.sound);
    } else if (!pick.effect.isEmpty()) {
        mime = new QMimeData;
        mime->setData(kFilterMime, pick.effect.toUtf8());
    }
    if (!mime)
        return;
    auto drag = new QDrag(source);
    drag->setMimeData(mime);
    drag->exec(Qt::CopyAction);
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
    if (item && (!item->data(0, kSoundRole).toString().isEmpty()
                 || !item->data(0, kTransitionRole).toString().isEmpty())) {
        const Pick pick = pickOf(item);
        showLargePreview(pick);
        if (!pick.sound.isEmpty())
            if (auto elements = qobject_cast<ElementsDock *>(m_stickers))
                elements->previewSound(pick.sound);
        return;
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
         << "-consumer" << "avformat:" + pngPath << "vcodec=png" << "terminate_on_pause=1"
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
