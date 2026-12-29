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
#include "cinematicmotion.h"
#include "effectsearch.h" // Patti'studio: multilingual search
#include <QShortcut>
#include <QSignalBlocker>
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
#include "models/markersmodel.h"
#include "models/multitrackmodel.h"
#include "commands/filtercommands.h"
#include "animatedoutline.h"
#include "brandlogo.h"
#include "frameeffect.h"
#include "statcard.h"

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QTemporaryDir>
#include <QUrl>
#include <QPixmap>
#include <QPixmapCache>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMovie>
#include <QImageReader>
#include <QListWidget>
#include <QMenu>
#include <QSettings>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QUndoStack>
#include <QGridLayout>
#include <QPushButton>
#include <QtMath>

#include <QApplication>
#include <algorithm>
#include <cmath>
#include <memory>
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
static const int kTemplateRole = Qt::UserRole + 5; // Patti'studio
static const QSize kCardIcon(100, 56);

static QStringList sections()
{
    return {QObject::tr("Essentials"), QObject::tr("Trending"), QObject::tr("Transitions"),
            QObject::tr("Looks"),      QObject::tr("Sound FX"),  QObject::tr("Particles"),
            QObject::tr("Game"),       QObject::tr("Epic Trailer"), QObject::tr("All effects"),
            // Patti'studio: added last so the chips above keep their places.
            QObject::tr("Recent"),     QObject::tr("Favorites"),   QObject::tr("Templates"),
            QObject::tr("Empatti"),    QObject::tr("Logo"),        QObject::tr("In & Out")};
}

// Patti'studio: Recent and Favorites remember picks by a short key, so a
// moved install still finds its overlays and sounds by name.
static const char *kRecentKey = "effectsBrowser/recent";
static const char *kFavoritesKey = "effectsBrowser/favorites";
static const int kRecentMax = 24;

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
        static const QStringList looks{"Cinematic Film", "VHS Retro", "Dreamy Glow", "Y2K Pop",
                                       "Neon Night", "Glitch Burst", "Black & White Film",
                                       "Strobe", "Glitch", "RGB Split", "Glow", "Vignette",
                                       "Echo Trails", "Chromatic Aberration", "Teal & Orange",
                                       "Bleach Bypass", "Cold Blue", "Golden Hour", "Faded Matte",
                                       "Letterbox 2.39", "Trailer Grade", "Color Isolate Red",
                                       "Motion Blur", "Edit CC", "Sniper Scope",
                                       "Night Vision", "Cyberpunk", "Retro Arcade",
                                       "Thermal Vision", "Vaporwave", "Horror",
                                       "Comic Book", "Underwater", "Western"};
        static const QStringList textTemplates{"Kill Card", "Text Callout", "Damage Number",
                                               "Match Card", "Name Tag", "Lower Third",
                                               "Caption", "Title Center", "Kill Feed",
                                               "Combo Counter", "Low HP Warning", "Score Popup",
                                               "Victory Banner", "Round Start", "Trailer Title",
                                               "Hype Word"};
        if (!meta->name().startsWith(QLatin1String("Patti'studio ")))
            return tr("My Presets");
        if (looks.contains(meta->name().mid(13)))
            return tr("Looks & Styles");
        static const QStringList intros{"Zoom Blur In", "Spin Blur In", "Flash Zoom In",
                                        "Shake Blur Hit"};
        if (intros.contains(meta->name().mid(13)))
            return tr("Trending: Zoom, Shake & Flash");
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
    m_search->setPlaceholderText(tr("Search effects or type “featured”"));
    // Patti'studio: find without leaving the panel or triggering a timeline shortcut.
    auto find = new QShortcut(QKeySequence::Find, this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, this, &EffectsBrowserDock::focusSearch);
    m_search->setToolTip(tr("Ctrl+F to search. Try cinematic, featured or favorites. "
                            "Down to browse, F for favorites, Enter to add, Esc to clear."));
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
    m_grid->installEventFilter(this);
    m_grid->viewport()->installEventFilter(this);
    connect(m_grid, &QListWidget::itemEntered, this, &EffectsBrowserDock::startHover);
    connect(m_grid, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        startTrial(pickOf(item));
    });
    connect(m_grid, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        applyPick(pickOf(item));
    });
    // Patti'studio: right-click a card to keep it in Favorites.
    m_grid->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_grid, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QListWidgetItem *item = m_grid->itemAt(pos);
        if (!item)
            return;
        const QString key = pickKey(pickOf(item));
        if (key.isEmpty())
            return;
        const bool isFavorite = m_favorites.contains(key);
        QMenu menu(this);
        QAction *toggle = menu.addAction(isFavorite ? tr("Remove from Favorites (F)")
                                                    : tr("Add to Favorites (F)"));
        if (menu.exec(m_grid->viewport()->mapToGlobal(pos)) == toggle && m_grid->itemAt(pos) == item)
            toggleFavorite(item);
    });
    connect(m_grid, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (m_grid->hasFocus())
            startHover(item);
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
    // A tried effect plays once and is taken back unless Keep was pressed:
    // nothing tried stays in the project (owner request 2026-12-10).
    m_trialTimer = new QTimer(this);
    m_trialTimer->setSingleShot(true);
    connect(m_trialTimer, &QTimer::timeout, this, [this]() {
        if (m_trialIndex < 0)
            return;
        const QString name = m_trial.name;
        MAIN.player()->pause();
        endTrial(false);
        emit statusMessage(tr("%1 was a try and is removed: double-click the card to add it.")
                               .arg(name));
    });
    // Any other edit keeps the effect being tried. Connected once the main
    // window exists: this dock is built inside the MainWindow constructor,
    // and MAIN there re-enters MainWindow::singleton(), which deadlocks on its
    // static guard (the app hung on its splash, 2026-12-10).
    QTimer::singleShot(0, this, [this]() {
        connect(MAIN.undoStack(), &QUndoStack::indexChanged, this, [this](int index) {
            // The effect's own panel may set properties (more undo steps)
            // right after it is added: those belong to the try. Only filter
            // parameter/keyframe steps are absorbed; any other edit (a cut, a
            // move, a new clip) made in those 2 s keeps the try, so Remove
            // never takes back the user's own work (review 2026-12-11).
            const QUndoCommand *last = index > 0 ? MAIN.undoStack()->command(index - 1)
                                                 : nullptr;
            const bool filterStep = last && last->id() >= Filter::UndoIdChangeParameter
                                    && last->id() <= Filter::UndoIdChangeKeyframe;
            if (!m_trialBusy && m_trialIndex >= 0 && index == m_trialIndex + 1 && filterStep
                && m_trialClock.elapsed() < 2000) {
                m_trialIndex = index;
                return;
            }
            if (!m_trialBusy && m_trialIndex >= 0 && index != m_trialIndex) {
                m_trialTimer->stop();
                m_trialIndex = -1;
                m_trial = Pick();
                m_trialBar->hide();
            }
        });
    });

    // Cut transition speed (owner list 2026-12-11: transitions with settings).
    m_speedRow = new QWidget(listPage);
    {
        auto row = new QHBoxLayout(m_speedRow);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        auto label = new QLabel(tr("Cut speed"), m_speedRow);
        label->setStyleSheet("color: #c8c8d0; font-size: 11px;");
        row->addWidget(label);
        const QList<QPair<QString, double>> speeds{{tr("Fast"), 0.2},
                                                   {tr("Normal"), 0.33},
                                                   {tr("Slow"), 0.6}};
        const double current = Settings.timelineCutTransitionLength();
        for (const auto &speed : speeds) {
            auto button = new QToolButton(m_speedRow);
            button->setText(speed.first);
            button->setToolTip(tr("Cut transitions play %1 s on each side of the cut")
                                   .arg(speed.second));
            button->setCheckable(true);
            button->setAutoExclusive(true);
            button->setChecked(qAbs(current - speed.second) < 0.01);
            button->setStyleSheet(
                "QToolButton { background: #222226; color: #c8c8d0; border: 1px solid #34343a;"
                " border-radius: 10px; padding: 2px 10px; font-size: 11px; }"
                " QToolButton:checked { background: #c8102e; color: white; border-color: #e01f3d; }");
            const double seconds = speed.second;
            connect(button, &QToolButton::clicked, this, [seconds]() {
                Settings.setTimelineCutTransitionLength(seconds);
            });
            row->addWidget(button);
        }
        row->addStretch(1);
    }
    m_speedRow->show();
    listLayout->addWidget(m_speedRow);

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

    const QStringList favorites = QSettings().value(kFavoritesKey).toStringList();
    m_favorites = QSet<QString>(favorites.cbegin(), favorites.cend());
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
    const QString search = EffectSearch::normalize(m_search->text());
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
    if (!search.isEmpty() || m_section != tr("All effects")) {
        // The cards preview themselves; the big preview is for the list.
        m_views->setCurrentWidget(m_grid);
        m_preview->hide();
        refreshGrid();
        return;
    }
    stopHover();
    m_speedRow->hide();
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
    // Patti'studio: a keyboard-only route through search, trial and apply.
    if (watched == m_grid && event->type() == QEvent::FocusOut)
        stopHover();
    if (watched == m_grid && event->type() == QEvent::ShortcutOverride) {
        auto key = static_cast<QKeyEvent *>(event);
        if (!key->modifiers() && (key->key() == Qt::Key_F || key->key() == Qt::Key_Space || key->key() == Qt::Key_Escape
                                  || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)) {
            event->accept();
            return true;
        }
    }
    if ((watched == m_grid || watched == m_search) && event->type() == QEvent::KeyPress) {
        auto key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape) {
            if (m_trialIndex >= 0)
                endTrial(false);
            else if (watched == m_grid)
                focusSearch();
            else if (!m_search->text().isEmpty())
                m_search->clear();
            else
                return false;
            return true;
        }
        if (watched == m_grid && m_grid->currentItem() && !key->modifiers()
            && (key->key() == Qt::Key_F || key->key() == Qt::Key_Space || key->key() == Qt::Key_Return
                || key->key() == Qt::Key_Enter)) {
            if (!key->isAutoRepeat()) {
                auto pick = pickOf(m_grid->currentItem());
                if (key->key() == Qt::Key_F)
                    toggleFavorite(m_grid->currentItem());
                else if (key->key() == Qt::Key_Space)
                    startTrial(pick);
                else
                    applyPick(pick);
            }
            return true;
        }
    }
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        auto key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (m_views->currentWidget() == m_grid) {
                if (m_grid->currentItem())
                    applyPick(pickOf(m_grid->currentItem()));
            } else {
                applyItem(m_list->currentItem());
            }
            return true;
        }
        if (key == Qt::Key_Down) {
            m_views->currentWidget()->setFocus();
            if (m_views->currentWidget() == m_grid && m_grid->currentItem()) {
                m_grid->currentItem()->setSelected(true);
                startHover(m_grid->currentItem());
            }
            return true;
        }
    } else if (m_grid && watched == m_grid->viewport()) {
        if (event->type() == QEvent::Leave || event->type() == QEvent::Hide) {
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
        // Patti'studio: a hidden list must not keep decoding a second movie.
        if (event->type() == QEvent::Hide && m_previewTimer) {
            m_previewTimer->stop();
            if (m_previewMovie)
                m_previewMovie->setPaused(true);
        } else if (event->type() == QEvent::Show && m_previewTimer) {
            QTimer::singleShot(0, this, [this]() {
                if (m_list->isVisible() && !m_previewTimer->isActive())
                    showLargePreview(pickOf(m_list->currentItem()));
            });
        }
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
                                           "basic3d", "pattistudioPunchZoom", "pattistudioShake",
                                           "Patti'studio Zoom Blur In",
                                           "Patti'studio Cinematic Impact"};
static const QStringList kEssentialTransitions{"zoomin", "whipleft", "flash", "glitch",
                                               "impactcut"};
// Short-form trends (CapCut help pages 2026: zoom and shake hits, beat sync,
// velocity / speed ramps, glitch and RGB split, flash, cinematic bars).
static const QStringList kTrendingEffects{"pattistudioRecoil",
                                          "Patti'studio Cinematic Impact",
                                          "Patti'studio Impact Frame",
                                          "Patti'studio Blackout Drop",
                                          "Patti'studio Shockwave Hit",
                                          "Patti'studio Invert Hit",
                                          "Patti'studio Afterimage Hit",
                                          "Patti'studio Damage Flash",
                                          "Patti'studio Kill Confirm",
                                          "Patti'studio Shield Hit",
                                          "Patti'studio Headshot",
                                          "Patti'studio Level Up",
                                          "Patti'studio Hype Word",
                                          "pattistudioHitStop",
                                          "pattistudioBeatSync", "pattistudioBeatLoop",
                                          "Patti'studio Zoom Blur In",
                                          "Patti'studio Spin Blur In",
                                          "Patti'studio Flash Zoom In",
                                          "Patti'studio Shake Blur Hit",
                                          "Patti'studio Chromatic Hit",
                                          "Patti'studio Whip Blur Hit",
                                          "pattistudioPunchZoom", "pattistudioPulseZoom",
                                          "pattistudioImpact", "pattistudioShake",
                                          "pattistudioSpeedRamp", "pattistudioFreezeReplay",
                                          "pattistudioZoomFocus", "pattistudioFlashIn",
                                          "pattistudioSpinIn", "pattistudioSwing",
                                          "pattistudioSlowZoom", "pattistudioBars",
                                          "pattistudioBlurIn", "frei0r.glitch0r",
                                          "frei0r.rgbsplit0r"};


// Patti'studio: the epic trailer kit (owner request 2026-12-12: what
// trailer and montage editors build in After Effects / Premiere Pro). The
// trailer presets first, then the effects, cuts, particles and sounds that
// trailers use with them.
static const QStringList kTrailerEffects{"Patti'studio Trailer Title",
                                         "Patti'studio Blackout Drop",
                                         "Patti'studio Rumble Build",
                                         "Patti'studio Shockwave Hit",
                                         "Patti'studio Trailer Grade",
                                         "Patti'studio Color Isolate Red",
                                         "Patti'studio Cinematic Impact",
                                         "Patti'studio Impact Frame",
                                         "pattistudioBars",
                                         "pattistudioSpeedRamp",
                                         "pattistudioHitStop",
                                         "pattistudioFreezeReplay",
                                         "Patti'studio Echo Trails",
                                         "Patti'studio Hype Word",
                                         "Patti'studio Invert Hit",
                                         "Patti'studio Afterimage Hit",
                                         "Patti'studio Damage Flash",
                                         "Patti'studio Sniper Scope",
                                         "Patti'studio Motion Blur",
                                         "Patti'studio Edit CC"};
static const QStringList kTrailerTransitions{"trailerhit", "filmburn", "lightleak", "daggerslash", "shadowfog", "invertflash", "impactcut", "lightsweep",
                                             "maskreveal", "flash",
                                             "dip", "whipleft"};
static const QStringList kTrailerOverlays{"Speed Lines", "Energy Ring", "Hit Marker",
                                          "Light Leak",  "Sparks Burst", "Smoke",
                                          "Explosion",   "Dust Motes"};
static const QStringList kTrailerSounds{"Trailer Boom", "Riser", "Impact Hit", "Hit Marker",
                                        "Woosh"};
// Patti'studio: the Empatti Motion Pack (Empatti brief, section 8) in one place.
static const QStringList kEmpattiEffects{"Patti'studio Seeker Chapter Card",
                                         "Patti'studio Seeker Chapter Tag",
                                         "Patti'studio Seeker Rating Line",
                                         "Patti'studio Seeker Replay Tag",
                                         "Patti'studio Seeker Final Question",
                                         "Patti'studio VS Impact",
                                         "Patti'studio Buff Arrow Pop",
                                         "Patti'studio Nerf Arrow Pop",
                                         "Patti'studio Damage Zoom",
                                         "Patti'studio Equipment Reveal",
                                         "Patti'studio Skill Spotlight",
                                         "Patti'studio Focus Blur",
                                         "Patti'studio Score Update",
                                         "Patti'studio Victory Screen",
                                         "Patti'studio Chapter Title Blur",
                                         "Patti'studio Before After Transition",
                                         "Patti'studio Rating Bars"};
static const QStringList kEmpattiTransitions{"lightsweep", "maskreveal"};
// Patti'studio: the How Good Is It? - Seeker toolkit, also under Empatti.
static const QStringList kSeekerTransitions{"daggerslash", "shadowfog"};
static const QStringList kSeekerOverlays{"Target Lock"};
static const QStringList kSeekerSounds{"Heartbeat",   "Reverse Whoosh", "Dagger Swish",
                                       "Deep Impact", "Target Lock",    "Magic Sweep",
                                       "Shadow Whisper", "Rise Tone",   "Fall Tone",
                                       "UI Click"};
static const QStringList kEmpattiSounds{"Critical Ding", "Trailer Boom", "Impact Hit", "Woosh",
                                        "Riser", "Game Entry Happy"};
// Patti'studio: clip entrance (in) and exit (out) animations in one chip
// (owner feedback 2026-12-16: they were only under All effects).
static const QStringList kInOutEffects{"pattistudioGlideIn", "pattistudioGlideOut",
                                       "pattistudioSnapIn", "pattistudioSnapOut",
                                       "Patti'studio Zoom Blur In",
                                       "Patti'studio Spin Blur In",
                                       "Patti'studio Flash Zoom In",
                                       "Patti'studio Zoom Punch In",
                                       "Patti'studio Flash In",
                                       "pattistudioSpinIn",
                                       "pattistudioZoomOut",
                                       "pattistudioBlurIn",
                                       "pattistudioBlurOut",
                                       "pattistudioFlashIn",
                                       "pattistudioFlashOut",
                                       "fadeInBrightness",
                                       "fadeOutBrightness"};
// Logo animations: add one to your logo (a PNG on a track above the video).
static const QStringList kLogoEffects{"Patti'studio Logo Slide Through",
                                      "Patti'studio Logo Slam",
                                      "Patti'studio Logo Glitch",
                                      "Patti'studio Logo Neon Flicker",
                                      "Patti'studio Logo Spin Reveal",
                                      "Patti'studio Logo Corner Watermark"};
static const QStringList kEmpattiOverlays{"Neon Border", "Electric Border", "Energy Ring"};
// Patti'studio: atmosphere filters (fog, particles, coloured light, side fade,
// rune circle) and their ready-made looks; under Empatti, Epic Trailer and
// Particles (owner request 2026-12-19: the trailer backgrounds, made in-app).
static const QStringList kAtmosphereEffects{"Patti'studio Class Reveal",
                                            "Patti'studio Arcane Circle",
                                            "Patti'studio Floor Sigil",
                                            "Patti'studio Mystic Fog",
                                            "Patti'studio Ember Glow",
                                            "Patti'studio Character Spotlight",
                                            "Patti'studio Snowfall",
                                            "pattistudioFogDrift",
                                            "pattistudioParticles",
                                            "pattistudioColorLight",
                                            "pattistudioSideFade",
                                            "pattistudioRuneCircle"};


// Ready-made preview clips, rendered once by scripts/elements/make_previews.py
// on a drawn sample scene and installed with the app. Browsing the panel
// never renders anything on the project (owner request 2026-12-10).
static QDir previewsDir()
{
    auto dir = QmlApplication::dataDir();
    dir.cd("shotcut");
    dir.cd("elements");
    dir.cd("previews");
    return dir;
}

static QString previewPath(const QString &effect)
{
    if (effect.isEmpty())
        return QString();
    QString name = effect;
    name.replace(QRegularExpression("[^A-Za-z0-9._-]"), "_");
    const QString path = previewsDir().filePath(name + ".webp");
    return QFileInfo::exists(path) ? path : QString();
}

static QString overlayPreviewPath(const QString &overlay)
{
    const QFileInfo info(overlay);
    return info.dir().filePath(info.completeBaseName() + ".webp");
}

// The animated preview of a card, or empty when it has none.
static QString moviePath(const QString &overlay, const QString &effect)
{
    if (!overlay.isEmpty())
        return overlayPreviewPath(overlay);
    return previewPath(effect);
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
    pick.templ = item->data(kTemplateRole).toString();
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

// Patti'studio: a favorite card wears a small star in its corner.
QPixmap EffectsBrowserDock::cardIcon(const Pick &pick)
{
    // Patti'studio: reuse the still when leaving a hover or rebuilding a grid.
    // Qt evicts old pixmaps under its shared memory limit. Stars stay live.
    const QString key = QStringLiteral("Patti/card/") + QString::number(devicePixelRatioF())
                        + '/' + pickKey(pick) + '/' + pick.name + '/' + pick.overlay;
    QPixmap pixmap;
    if (!QPixmapCache::find(key, &pixmap)) {
        pixmap = cardArt(pick);
        QPixmapCache::insert(key, pixmap);
    }
    if (!m_favorites.contains(pickKey(pick)))
        return pixmap;
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath star;
    const QPointF center(kCardIcon.width() - 10, 10);
    for (int i = 0; i < 10; ++i) {
        const double radius = (i % 2) ? 2.6 : 6.5;
        const double angle = qDegreesToRadians(-90.0 + i * 36.0);
        const QPointF point(center.x() + radius * qCos(angle), center.y() + radius * qSin(angle));
        if (i == 0)
            star.moveTo(point);
        else
            star.lineTo(point);
    }
    star.closeSubpath();
    p.setPen(QPen(QColor(0, 0, 0, 160), 1.2));
    p.setBrush(QColor("#ffc83d"));
    p.drawPath(star);
    return pixmap;
}

QPixmap EffectsBrowserDock::cardArt(const Pick &pick)
{
    if (pick.templ == QLatin1String("logo:choose")) {
        // The chosen logo itself, or a hint to choose one.
        QPixmap pixmap(kCardIcon * devicePixelRatioF());
        pixmap.setDevicePixelRatio(devicePixelRatioF());
        pixmap.fill(QColor("#141418"));
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        const QString logo = BrandLogo::path();
        QImage image;
        if (!logo.isEmpty()) {
            QImageReader reader(BrandLogo::preparedFile(logo));
            image = reader.read();
        }
        const QRectF box(QPointF(0, 0), QSizeF(kCardIcon));
        if (!image.isNull()) {
            const QSizeF size = QSizeF(image.size()).scaled(box.size() * 0.86, Qt::KeepAspectRatio);
            p.drawImage(QRectF(box.center() - QPointF(size.width() / 2, size.height() / 2), size), image);
        } else {
            p.setPen(QColor("#d9d9d9"));
            p.drawText(box, Qt::AlignCenter, tr("+ Choose\nyour logo"));
        }
        p.end();
        return pixmap;
    }
    if (pick.templ.startsWith(QLatin1String("outline:"))) {
        // A round badge with the frame drawn round it.
        const auto style = AnimatedOutline::styleFor(pick.templ.mid(8));
        QPixmap pixmap(kCardIcon * devicePixelRatioF());
        pixmap.setDevicePixelRatio(devicePixelRatioF());
        pixmap.fill(QColor("#141418"));
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF c(kCardIcon.width() / 2.0, kCardIcon.height() / 2.0);
        const double r = kCardIcon.height() * 0.3;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#3a3f47"));
        p.drawEllipse(c, r, r);
        QPainterPath ring;
        const bool electric = style.id == QLatin1String("electric");
        for (int i = 0; i <= 48; ++i) {
            const double a = i * 6.283185307179586 / 48;
            const double rr = r + 2 + (electric ? ((i % 2) ? 3.5 : -1.0) : 0.0);
            const QPointF pt(c.x() + rr * std::cos(a), c.y() + rr * std::sin(a));
            if (i == 0)
                ring.moveTo(pt);
            else
                ring.lineTo(pt);
        }
        for (const auto &pass : {std::pair<double, int>{9, 50}, {5, 110}, {2, 255}}) {
            QColor col = pass.second == 255 ? style.color.lighter(160) : style.color;
            col.setAlpha(pass.second);
            QBrush brush(col);
            if (style.id == QLatin1String("rgb")) {
                QConicalGradient hues(c, 0);
                for (int h = 0; h <= 6; ++h)
                    hues.setColorAt(h / 6.0, QColor::fromHsv((h * 60) % 360, 230, 255, pass.second));
                brush = QBrush(hues);
            }
            p.setPen(QPen(brush, pass.first * (style.id == QLatin1String("pulse") ? 1.4 : 1.0), Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(ring);
        }
        if (style.id == QLatin1String("fire")) {
            // Little flames licking up from the top of the ring.
            for (int i = 0; i < 9; ++i) {
                const double a = 3.6 + i * 0.27;
                const QPointF base(c.x() + r * std::cos(a), c.y() + r * std::sin(a));
                const double tall = 7 + 5 * std::abs(std::sin(i * 2.1));
                QPainterPath flame(base + QPointF(-3, 0));
                flame.quadTo(base + QPointF(-2, -tall * 0.6), base + QPointF(0, -tall));
                flame.quadTo(base + QPointF(2, -tall * 0.6), base + QPointF(3, 0));
                p.setPen(Qt::NoPen);
                p.setBrush(style.color.lighter(130));
                p.drawPath(flame);
            }
        }
        p.end();
        return pixmap;
    }
    if (pick.templ.startsWith(QLatin1String("statcard"))) {
        QPixmap pixmap(kCardIcon * devicePixelRatioF());
        pixmap.fill(QColor("#141418"));
        QPainter p(&pixmap);
        StatCard::Card card = StatCard::Card::defaultsFor(
            pick.templ.contains('#') ? pick.templ.section('#', 1) : QStringLiteral("stats"));
        if (pick.templ.contains(':'))
            StatCard::applyTheme(card, pick.templ.section(':', 1).section('#', 0, 0));
        if (card.kind == "scoreboard") {
            const QSize canvas(1920, 1080);
            const QRectF panel = StatCard::panelRect(card, canvas);
            const double zoom = pixmap.width() * 0.96 / panel.width();
            p.translate(pixmap.width() / 2.0, pixmap.height() / 2.0);
            p.scale(zoom, zoom);
            p.translate(-panel.center());
            StatCard::paint(p, card, canvas, 0);
        } else {
            StatCard::paint(p, card, pixmap.size(), 100.0);
        }
        p.end();
        pixmap.setDevicePixelRatio(devicePixelRatioF());
        return pixmap;
    }
    QPixmap pixmap(kCardIcon * devicePixelRatioF());
    pixmap.setDevicePixelRatio(devicePixelRatioF());
    pixmap.fill(QColor("#141418"));
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF box(QPointF(0, 0), QSizeF(kCardIcon));
    const QString movie = moviePath(pick.overlay, pick.effect);
    if (!movie.isEmpty()) {
        QImageReader reader(movie);
        if (!pick.effect.isEmpty() && reader.imageCount() > 3)
            reader.jumpToImage(reader.imageCount() * 2 / 5); // the effect at work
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
    } else {
        // No ready-made preview: the effect's initials on a dark card.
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
        // Patti'studio: both sample shots stay identical throughout a transition.
        const QString key = (b ? QStringLiteral("Patti/shotB/") : QStringLiteral("Patti/shotA/"))
                            + QString::number(dpr);
        QPixmap pm;
        if (QPixmapCache::find(key, &pm))
            return pm;
        pm = QPixmap(kCardIcon * dpr);
        pm.setDevicePixelRatio(dpr);
        QPainter q(&pm);
        q.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(box.topLeft(), box.bottomRight());
        g.setColorAt(0, b ? QColor("#1e88e5") : QColor("#c8102e"));
        g.setColorAt(1, b ? QColor("#00bfa5") : QColor("#ff8f00"));
        q.fillRect(box, g);
        // The sample scene of the effect previews, so all cards look alike.
        static const QImage shotA(previewsDir().filePath("_shot_a.png"));
        static const QImage shotB(previewsDir().filePath("_shot_b.png"));
        const QImage &image = b ? shotB : shotA;
        if (!image.isNull())
            q.drawImage(box, image);
        q.setPen(QColor(255, 255, 255, 220));
        QFont font = q.font();
        font.setBold(true);
        font.setPixelSize(22);
        q.setFont(font);
        q.drawText(box.adjusted(6, 0, 0, -4), Qt::AlignLeft | Qt::AlignBottom, b ? "B" : "A");
        q.end();
        QPixmapCache::insert(key, pm);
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
    if (CinematicMotion::supports(style)) {
        const auto pose = CinematicMotion::pose(style, first, first ? u : 1 - u);
        const QPointF offset(w * pose.x / 100, h * pose.y / 100);
        const auto &shotFrame = first ? a : b;
        drawScaled(shotFrame, pose.zoom, 0, offset);
        // Approximate directional softness with short exposures on the sample shot.
        if (pose.sigma > 0.1) {
            const double sx = pose.sigma * .18;
            const double sy = sx * CinematicMotion::verticalRatio(style);
            p.setOpacity(0.15);
            for (int i : {-2, -1, 1, 2}) {
                drawScaled(shotFrame, pose.zoom, 0, offset + QPointF(i * sx, 0));
                drawScaled(shotFrame, pose.zoom, 0, offset + QPointF(0, i * sy));
            }
            p.setOpacity(1);
        }
        if (pose.split != 0) {
            QLinearGradient fringe(box.topLeft(), box.topRight());
            fringe.setColorAt(0, QColor(255, 40, 105, 120));
            fringe.setColorAt(0.5, Qt::transparent);
            fringe.setColorAt(1, QColor(0, 220, 255, 120));
            p.setOpacity(qAbs(pose.split) / 0.067);
            p.fillRect(box, fringe);
            p.setOpacity(1);
        }
        if (pose.light < 1)
            p.fillRect(box, QColor(0, 0, 0, qRound((1 - pose.light) * 255)));
        else
            p.fillRect(box, QColor(255, 255, 255, qRound((pose.light - 1) * 145)));
    } else if (style == "dissolve") {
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
    } else if (style == "whipleft" || style == "whipright" || style == "slideup" || style == "slidedown") {
        const double sign = style == "whipright" ? 1.0 : -1.0;
        const bool vertical = style.startsWith("slide");
        const double down = style == "slidedown" ? -1.0 : 1.0;
        const double d = first ? inA : -(1.0 - outB);
        const QPointF shift = vertical ? QPointF(0, -d * h * down) : QPointF(sign * d * w, 0);
        drawScaled(first ? a : b, 1.0, 0.0, shift);
        drawScaled(first ? b : a, 1.0, 0.0,
                   shift + (vertical ? QPointF(0, (first ? h : -h) * down) : QPointF(first ? -sign * w : sign * w, 0)));
    } else if (style == "flashzoom") {
        drawScaled(first ? a : b, first ? 1.0 + 0.45 * inA : 1.35 - 0.35 * outB, 0.0, QPointF());
        p.setOpacity(0.6 * (first ? inA : 1.0 - outB));
        p.fillRect(box, Qt::white);
    } else if (style == "glitchpixel") {
        const double amount = first ? inA : 1.0 - outB;
        const int blocks = qMax(6, int(64 * (1.0 - 0.85 * amount)));
        const QPixmap &src = first ? a : b;
        const QPixmap small = src.scaled(blocks, qMax(2, blocks * 9 / 16), Qt::IgnoreAspectRatio,
                                         Qt::SmoothTransformation);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawPixmap(box, small, QRectF(small.rect()));
        p.setCompositionMode(QPainter::CompositionMode_Plus);
        p.setOpacity(0.45 * amount);
        p.drawPixmap(box.translated(8 * amount, 0), small, QRectF(small.rect()));
    } else if (TimelineDock::isPatternWipe(style)) {
        // The same pattern as the real wipe, on a coarse grid.
        p.drawPixmap(box, a, QRectF(a.rect()));
        QPainterPath path;
        const int cols = 64, rows = 36;
        const double cw = w / cols, ch = h / rows;
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i)
                if (TimelineDock::patternWipe(style, (i + 0.5) / cols, (j + 0.5) / rows) < t)
                    path.addRect(QRectF(box.left() + i * cw, box.top() + j * ch, cw + 0.5, ch + 0.5));
        p.setClipPath(path);
        p.drawPixmap(box, b, QRectF(b.rect()));
    } else if (style == "pixelate") {
        const double amount = first ? inA : 1.0 - outB;
        const int blocks = qMax(4, int(64 * (1.0 - amount)));
        const QPixmap &src = first ? a : b;
        const QPixmap small = src.scaled(blocks, qMax(2, blocks * 9 / 16), Qt::IgnoreAspectRatio,
                                         Qt::SmoothTransformation);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawPixmap(box, small, QRectF(small.rect()));
    } else if (style == "trailerhit") {
        // A falls to black; B slams in with a flash and settles from a punch-in.
        drawScaled(first ? a : b, first ? 1.0 : 1.3 - 0.3 * outB, 0.0, QPointF());
        p.setOpacity(first ? inA : 0.85 * (1.0 - outB));
        p.fillRect(box, first ? Qt::black : Qt::white);
    } else if (style == "invertflash") {
        // A negative black-and-white flash on the cut, B punches in.
        const QPixmap &src = first ? a : b;
        if (t > 0.4 && t < 0.6) {
            QImage negative = src.toImage().convertToFormat(QImage::Format_Grayscale8);
            negative.invertPixels();
            drawScaled(QPixmap::fromImage(negative), first ? 1.0 : 1.2 - 0.2 * outB, 0.0, QPointF());
        } else {
            drawScaled(src, first ? 1.0 : 1.2 - 0.2 * outB, 0.0, QPointF());
        }
    } else if (style == "filmburn") {
        // Warm light burns in to the cut and B develops out of it.
        const double e = first ? u * u : qPow(1.0 - u, 3.0);
        p.drawPixmap(box, first ? a : b, QRectF(a.rect()));
        QRadialGradient burn(box.center() + QPointF(w * 0.15, -h * 0.1), w * 0.75);
        burn.setColorAt(0, QColor(255, 236, 190));
        burn.setColorAt(0.45, QColor(255, 140, 40));
        burn.setColorAt(1, QColor(170, 30, 10));
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        p.setOpacity(qMin(1.0, 1.1 * e));
        p.fillRect(box, burn);
    } else if (style == "stretch") {
        // The picture stretches sideways into the cut, B snaps back.
        const double e = first ? u * u : qPow(1.0 - u, 3.0);
        const double sx = 1.0 + (first ? 1.6 : 1.3) * e, sy = 1.0 + 0.08 * e;
        p.save();
        p.translate(box.center());
        p.scale(sx, sy);
        p.translate(-box.center());
        const QPixmap &src = first ? a : b;
        p.drawPixmap(box, src, QRectF(src.rect()));
        p.setOpacity(0.25 * e);
        for (int i : {-3, 3})
            p.drawPixmap(box.translated(i * e * 4, 0), src, QRectF(src.rect()));
        p.restore();
    } else if (style == "lightsweep") {
        // A slanted band of light crosses from the left edge to the right.
        p.drawPixmap(box, first ? a : b, QRectF(a.rect()));
        const double x = box.left() + (-0.15 + 1.3 * t) * w;
        p.save();
        p.translate(x, box.center().y());
        p.rotate(20);
        QLinearGradient band(-w * 0.08, 0, w * 0.08, 0);
        band.setColorAt(0, QColor(255, 255, 255, 0));
        band.setColorAt(0.5, QColor(255, 255, 255, 200));
        band.setColorAt(1, QColor(255, 255, 255, 0));
        p.setCompositionMode(QPainter::CompositionMode_Plus);
        p.fillRect(QRectF(-w * 0.08, -h, w * 0.16, 2 * h), band);
        p.restore();
    } else if (style == "lightleak") {
        // A wide soft amber light drifts across and swells over the cut, a
        // fainter rose band trailing it.
        p.drawPixmap(box, first ? a : b, QRectF(a.rect()));
        const double e = 1.0 - qAbs(2.0 * t - 1.0);
        auto leak = [&](double x, double half, double angle, const QColor &c, double strength) {
            p.save();
            p.translate(box.left() + x * w, box.center().y());
            p.rotate(angle);
            QLinearGradient band(-w * half, 0, w * half, 0);
            QColor edge = c;
            edge.setAlpha(0);
            QColor mid = c;
            mid.setAlpha(qBound(0, int(255 * strength), 255));
            band.setColorAt(0, edge);
            band.setColorAt(0.5, mid);
            band.setColorAt(1, edge);
            p.setCompositionMode(QPainter::CompositionMode_Screen);
            p.fillRect(QRectF(-w * half, -h, 2 * w * half, 2 * h), band);
            p.restore();
        };
        leak(-0.45 + 1.9 * t, 0.3 + 0.7 * e, -24, QColor(255, 170, 70), 0.35 + 0.6 * e);
        leak(-0.65 + 1.9 * t, 0.18 + 0.5 * e, -38, QColor(255, 90, 140), 0.25 + 0.3 * e);
    } else if (style == "daggerslash") {
        // A violet then a crimson blade stroke cross the frame; the pieces
        // slide apart into the cut and back together on B as the light fades.
        auto ramp = [](double x) {
            x = qBound(0.0, x, 1.0);
            return x * x * (3 - 2 * x);
        };
        const double draw1 = first ? ramp(u / 0.4) : 1.0;
        const double draw2 = first ? ramp((u - 0.3) / 0.4) : 1.0;
        const double split = (first ? ramp((u - 0.7) / 0.3) : ramp((0.6 - u) / 0.6)) * 0.035 * w;
        const double glow = first ? 1.0 : qPow(1.0 - u, 3.0);
        const QPixmap &src = first ? a : b;
        const QPointF c = box.center();
        const double reach = qSqrt(w * w + h * h);
        const double angles[2] = {33, -33};
        // The four pieces between the two strokes, each slid along both.
        for (int quarter = 0; quarter < 4; ++quarter) {
            const int s1 = quarter & 1 ? 1 : -1, s2 = quarter & 2 ? 1 : -1;
            QPainterPath piece;
            piece.addRect(box);
            QPointF shift;
            for (int i = 0; i < 2; ++i) {
                const double rad = qDegreesToRadians(angles[i]);
                const QPointF along(qCos(rad), qSin(rad)), across(-qSin(rad), qCos(rad));
                const int side = i ? s2 : s1;
                QPainterPath half;
                QPolygonF poly;
                poly << c - along * reach << c + along * reach << c + along * reach + across * side * reach
                     << c - along * reach + across * side * reach;
                half.addPolygon(poly);
                piece = piece.intersected(half);
                shift += along * side * split * 0.5;
            }
            p.save();
            p.setClipPath(piece);
            p.drawPixmap(box.translated(shift), src, QRectF(src.rect()));
            p.restore();
        }
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        const QColor colors[2] = {QColor("#a855f7"), QColor("#d81838")};
        const double draws[2] = {draw1, draw2};
        for (int i = 0; i < 2; ++i) {
            if (draws[i] <= 0.0 || glow <= 0.0)
                continue;
            const double rad = qDegreesToRadians(angles[i]);
            const QPointF along(qCos(rad), qSin(rad));
            const QPointF start = c - along * reach / 2, end = start + along * reach * draws[i];
            QColor halo = colors[i];
            halo.setAlphaF(0.55 * glow);
            p.setPen(QPen(halo, 7, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(start, end);
            p.setPen(QPen(QColor(255, 255, 255, int(235 * glow)), 2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(start, end);
        }
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    } else if (style == "shadowfog") {
        // Violet smoke closes in from the edges; the cut is under it.
        const double amount = first ? u * u : 1.0 - outB;
        drawScaled(first ? a : b, 1.0 + 0.06 * amount, 0, QPointF());
        QRadialGradient fog(box.center(), qSqrt(w * w + h * h) / 2);
        const double edge = qBound(0.0, 1.05 - amount * 1.2, 1.0);
        fog.setColorAt(0, QColor(72, 16, 120, amount > 0.95 ? 245 : 0));
        fog.setColorAt(qMax(0.0, edge - 0.25), QColor(72, 16, 120, amount > 0.95 ? 245 : 0));
        fog.setColorAt(qMin(1.0, edge + 0.05), QColor(40, 8, 70, int(245 * qMin(1.0, amount * 3))));
        fog.setColorAt(1, QColor(20, 4, 36, int(250 * qMin(1.0, amount * 3))));
        p.fillRect(box, fog);
    } else if (style == "maskreveal") {
        // A dips to black; B opens from a small round window that grows.
        if (first) {
            p.drawPixmap(box, a, QRectF(a.rect()));
            p.setOpacity(inA);
            p.fillRect(box, Qt::black);
        } else {
            p.fillRect(box, Qt::black);
            QPainterPath path;
            const double r = 0.02 + 0.88 * outB;
            path.addEllipse(box.center(), w * r, h * r);
            p.setClipPath(path);
            p.drawPixmap(box, b, QRectF(b.rect()));
        }
    } else if (style == "strobe") {
        p.drawPixmap(box, first ? a : b, QRectF(a.rect()));
        const int step = int(t * 20);
        if (t > 0.35 && t < 0.65)
            p.fillRect(box, step % 2 ? Qt::white : Qt::black);
    } else if (style == "chromazoom" || style == "impactcut") {
        const double amp = first ? inA : 1.0 - outB;
        const double zoom = style == "chromazoom" ? (first ? 1.0 + 0.5 * inA : 1.4 - 0.4 * outB)
                                                  : (first ? 1.0 + 0.25 * inA : 1.14);
        const int step = int(t * 24);
        const double jx = qSin(step * 12.9898 + 78.233) * 43758.5453;
        const double r = style == "impactcut" && !first ? 2 * (jx - qFloor(jx)) - 1 : 0.0;
        drawScaled(first ? a : b, zoom, 0.0, QPointF(r * 6 * amp, -r * 4 * amp));
        p.setCompositionMode(QPainter::CompositionMode_Plus);
        p.setOpacity(0.45 * amp);
        drawScaled(first ? a : b, zoom, 0.0, QPointF(10 * amp, 0));
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        if (style == "impactcut" && !first) {
            p.setOpacity(0.7 * amp);
            p.fillRect(box, Qt::white);
        }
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
    item->setToolTip(pick.transition.isEmpty()
                         ? tr("%1 — Enter to add").arg(pick.name)
                         : tr("%1 — Move to a cut. Space to try, Enter to apply, Esc to cancel.")
                               .arg(pick.name));
    item->setData(kIdRole, pick.effect);
    item->setData(kOverlayRole, pick.overlay);
    item->setData(kTransitionRole, pick.transition);
    item->setData(kSoundRole, pick.sound);
    item->setData(kTemplateRole, pick.templ);
    item->setIcon(QIcon(cardIcon(pick)));
    item->setSizeHint(QSize(kCardIcon.width() + 8, kCardIcon.height() + 30));
    return item;
}

void EffectsBrowserDock::refreshGrid()
{
    stopHover();
    const QSignalBlocker rebuilding(m_grid);
    m_grid->clear();
    const QString search = EffectSearch::normalize(m_search->text());
    const auto words = search.split(' ', Qt::SkipEmptyParts);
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
    Pick statCard;
    statCard.templ = QStringLiteral("statcard");
    statCard.name = tr("Stat Card (How Good Is It)");
    // Patti'studio: first screen shortcuts also work via search and Favorites.
    const QList<Pick> boards{pickFromKey("x:statcard:aurora#scoreboard"),
                             pickFromKey("x:statcard:ember#scoreboard")};
    const bool featured = search == "featured";
    if (featured || (search.isEmpty() && m_section == tr("Essentials"))) {
        for (const auto &style : styles)
            if (CinematicMotion::supports(style.first) || style.first == "filmburn"
                || style.first == "stretch" || style.first == "lightleak")
                picks << Pick{{}, {}, style.first, {}, style.second};
        picks << effectPick("pattistudioRecoil") << boards;
        for (const auto &id : {"pattistudioGlideIn", "pattistudioGlideOut",
                               "pattistudioSnapIn", "pattistudioSnapOut"})
            picks << effectPick(id);
    }
    if (search == "favorites" || search == "recent") {
        const auto key = search == "favorites" ? kFavoritesKey : kRecentKey;
        for (const auto &item : QSettings().value(key).toStringList())
            picks << pickFromKey(item);
    } else if (featured) {
        picks << pickFromKey("x:statcard:aurora") << pickFromKey("x:statcard:ember");
    } else if (!search.isEmpty()) {
        // Patti'studio: build results directly. Avoid constructing a second,
        // hidden tree and starting its preview timer on every keystroke.
        // Search: one flat list of matches, best first (name starts with it).
        // Video effects before audio effects; audio ones are marked.
        QList<const Entry *> found[4];
        const QString audio = tr("Audio");
        for (const auto &entry : std::as_const(m_entries)) {
            const QString name = entry.name.toLower();
            const int group = entry.category == audio ? 2 : 0;
            if (name.startsWith(search))
                found[group] << &entry;
            else if (EffectSearch::matches(words, name + ' ' + entry.keywords))
                found[group + 1] << &entry;
        }
        // The keyers go before Chroma Hold (owner report: searching "chroma"
        // and pressing Enter added Chroma Hold, which does not key anything).
        static const QStringList preferred{"pattiGreenRemoval", "frei0r.bluescreen0r", "frei0r.select0r"};
        for (auto &list : found)
            std::stable_sort(list.begin(), list.end(), [](const Entry *x, const Entry *y) {
                const int px = preferred.indexOf(x->id), py = preferred.indexOf(y->id);
                return (px < 0 ? 99 : px) < (py < 0 ? 99 : py);
            });
        for (const auto &list : found) {
            for (auto entry : list) {
                Pick pick;
                pick.effect = entry->id;
                pick.name = entry->category == audio ? tr("%1 (audio)").arg(entry->name) : entry->name;
                picks << pick;
            }
        }
        int topCount = 0;
        for (const auto &path : std::as_const(m_overlays)) {
            auto overlay = overlayPick(path);
            if (!EffectSearch::matches(words, overlay.name))
                continue;
            const bool prefix = overlay.name.startsWith(search, Qt::CaseInsensitive);
            overlay.name = tr("%1 (overlay)").arg(overlay.name);
            if (prefix)
                picks.insert(topCount++, overlay);
            else
                picks << overlay;
        }
        for (const auto &style : styles) {
            auto terms = style.second + ' ' + style.first;
            if (CinematicMotion::supports(style.first))
                terms += QStringLiteral(" cinematic");
            if (style.first == "skyfall")
                terms += QStringLiteral(" vertical whip drop");
            else if (style.first == "eclipse")
                terms += QStringLiteral(" dark dip");
            else if (style.first == "echopunch")
                terms += QStringLiteral(" impact zoom rgb");
            if (EffectSearch::matches(words, terms) || QStringLiteral("transition").startsWith(search)
                || (words.contains("transition") && EffectSearch::matches(words, terms + " transition")))
                picks << Pick{{}, {}, style.first, {}, style.second};
        }
        for (const auto &path : std::as_const(m_sounds))
            if (EffectSearch::matches(words, QFileInfo(path).completeBaseName()))
                picks << soundPick(path);
        if (statCard.name.toLower().contains(search) || QStringLiteral("template").contains(search)
            || QStringLiteral("stats bars rating").contains(search))
            picks.prepend(statCard);
        for (const auto &board : boards)
            if (board.name.toLower().contains(search) || search == "cinematic")
                picks << board;
        for (const auto &theme : StatCard::themes())
            if (theme.second.toLower().contains(search))
                picks << pickFromKey("x:statcard:" + theme.first);
        for (const auto &kind : StatCard::kinds()) {
            const QString words = kind.second.toLower() + QStringLiteral(" ") + kind.first;
            if (kind.first != "stats" && words.contains(search)) {
                Pick card;
                card.templ = QStringLiteral("statcard#") + kind.first;
                card.name = kind.second;
                picks.prepend(card);
            }
        }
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
        for (const auto &id : kAtmosphereEffects)
            picks << effectPick(id);
        for (const auto &path : std::as_const(m_overlays))
            picks << overlayPick(path);
    } else if (m_section == tr("Templates")) {
        // Patti'studio: the stat card template, the other cards of the series
        // (comparison, verdict, match, guest), then the stat card per theme.
        picks << boards << statCard;
        for (const auto &kind : StatCard::kinds()) {
            if (kind.first == "stats")
                continue;
            Pick card;
            card.templ = QStringLiteral("statcard#") + kind.first;
            card.name = kind.second;
            picks << card;
        }
        for (const auto &theme : StatCard::themes()) {
            Pick themed;
            themed.templ = QStringLiteral("statcard:") + theme.first;
            themed.name = tr("Stat Card: %1").arg(theme.second);
            picks << themed;
        }
    } else if (m_section == tr("Empatti")) {
        for (const auto &id : kEmpattiEffects)
            picks << effectPick(id);
        for (const auto &id : kAtmosphereEffects)
            picks << effectPick(id);
        for (const auto &style : styles)
            if (kEmpattiTransitions.contains(style.first) || kSeekerTransitions.contains(style.first))
                picks << Pick{{}, {}, style.first, {}, style.second};
        for (const auto &path : std::as_const(m_overlays))
            if (kEmpattiOverlays.contains(QFileInfo(path).completeBaseName())
                || kSeekerOverlays.contains(QFileInfo(path).completeBaseName()))
                picks << overlayPick(path);
        for (const auto &path : std::as_const(m_sounds)) {
            const QString name = QFileInfo(path).completeBaseName();
            if (kEmpattiSounds.contains(name) || kSeekerSounds.contains(name))
                picks << soundPick(path);
        }
    } else if (m_section == tr("In & Out")) {
        for (const auto &id : kInOutEffects)
            picks << effectPick(id);
        emit statusMessage(tr("Select a clip and pick one: In effects play at the clip's start, "
                              "Out effects at its end. Change the length in Effect Controls."));
    } else if (m_section == tr("Logo")) {
        Pick myLogo;
        myLogo.templ = QStringLiteral("logo:choose");
        myLogo.name = tr("My Logo");
        picks << myLogo;
        for (const auto &id : kLogoEffects)
            picks << effectPick(id);
        for (const auto &preset : AnimatedOutline::presets()) {
            Pick outline;
            outline.templ = QStringLiteral("outline:") + preset.first;
            outline.name = preset.second;
            picks << outline;
        }
        for (const auto &style : styles)
            if (kEmpattiTransitions.contains(style.first))
                picks << Pick{{}, {}, style.first, {}, style.second};
        for (const auto &path : std::as_const(m_overlays))
            if (kEmpattiOverlays.contains(QFileInfo(path).completeBaseName()))
                picks << overlayPick(path);
        emit statusMessage(tr("Pick a logo animation: your logo goes above the video at the "
                              "playhead with the animation. My Logo changes the logo."));
    } else if (m_section == tr("Epic Trailer")) {
        for (const auto &id : kTrailerEffects)
            picks << effectPick(id);
        for (const auto &id : kAtmosphereEffects)
            picks << effectPick(id);
        for (const auto &style : styles)
            if (kTrailerTransitions.contains(style.first))
                picks << Pick{{}, {}, style.first, {}, style.second};
        for (const auto &path : std::as_const(m_overlays))
            if (kTrailerOverlays.contains(QFileInfo(path).completeBaseName()))
                picks << overlayPick(path);
        for (const auto &path : std::as_const(m_sounds))
            if (kTrailerSounds.contains(QFileInfo(path).completeBaseName()))
                picks << soundPick(path);
    } else if (m_section == tr("Recent") || m_section == tr("Favorites")) {
        const char *settingsKey = m_section == tr("Recent") ? kRecentKey : kFavoritesKey;
        for (const auto &key : QSettings().value(settingsKey).toStringList())
            picks << pickFromKey(key);
        if (picks.isEmpty())
            emit statusMessage(m_section == tr("Recent")
                                   ? tr("Effects you add show up here.")
                                   : tr("Right-click any card to add it to Favorites."));
    } else if (m_section == tr("Game")) {
        for (const auto &entry : std::as_const(m_entries))
            if (entry.category == tr("Game Combos & Highlights")
                || entry.category == tr("Game Text & Cards") || entry.category == tr("My Presets"))
                picks << effectPick(entry.id);
    }
    // Patti'studio: one card per result, even if also featured in Essentials.
    QSet<QString> shown;
    bool transitions = false;
    for (const auto &pick : std::as_const(picks)) {
        if (pick.isEmpty())
            continue;
        const auto id = pickKey(pick);
        if (!id.isEmpty() && shown.contains(id))
            continue;
        shown.insert(id);
        transitions |= !pick.transition.isEmpty();
        addCard(pick);
    }
    m_speedRow->setVisible(transitions);
    if (m_grid->count() > 0)
        m_grid->setCurrentRow(0, QItemSelectionModel::NoUpdate);
    else if (!search.isEmpty())
        emit statusMessage(tr("No matches. Try a shorter search or press Esc to clear."));
}

// Patti'studio: the same single favorite action works in search and the category grid.
void EffectsBrowserDock::toggleFavorite(QListWidgetItem *item)
{
    const auto key = pickKey(pickOf(item));
    if (key.isEmpty())
        return;
    auto favorites = QSettings().value(kFavoritesKey).toStringList();
    const bool removed = favorites.removeAll(key) > 0;
    if (!removed)
        favorites.prepend(key);
    QSettings().setValue(kFavoritesKey, favorites);
    m_favorites = QSet<QString>(favorites.cbegin(), favorites.cend());
    emit statusMessage(removed ? tr("%1 removed from Favorites").arg(item->text())
                               : tr("%1 added to Favorites").arg(item->text()));
    const auto search = EffectSearch::normalize(m_search->text());
    if (removed && (search == "favorites" || (search.isEmpty() && m_section == tr("Favorites")))) {
        const int row = m_grid->row(item);
        stopHover();
        delete m_grid->takeItem(row);
        if (m_grid->count())
            m_grid->setCurrentRow(qMin(row, m_grid->count() - 1));
    } else {
        if (item == m_hoverItem)
            stopHover();
        else
            item->setIcon(QIcon(cardIcon(pickOf(item))));
    }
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
    const QString movie = moviePath(pick.overlay, pick.effect);
    if (!movie.isEmpty()) {
        m_hoverMovie = new QMovie(movie, QByteArray(), this);
        m_hoverMovie->setScaledSize(kCardIcon * devicePixelRatioF());
        connect(m_hoverMovie, &QMovie::frameChanged, this, [this]() {
            if (m_hoverItem && m_hoverMovie) {
                QPixmap frame = m_hoverMovie->currentPixmap();
                frame.setDevicePixelRatio(devicePixelRatioF());
                m_hoverItem->setIcon(QIcon(frame));
            }
        });
        m_hoverMovie->start();
    } else if (!pick.transition.isEmpty()) {
        m_hoverTimer->start();
    }
}

void EffectsBrowserDock::stopHover()
{
    m_hoverTimer->stop();
    m_transitionPreview.reset();
    if (m_hoverMovie) {
        m_hoverMovie->stop();
        m_hoverMovie->deleteLater();
        m_hoverMovie = nullptr;
    }
    if (m_hoverItem)
        m_hoverItem->setIcon(QIcon(cardIcon(pickOf(m_hoverItem))));
    m_hoverItem = nullptr;
}

// Transitions are painted, not rendered: two cards and the move between them.
void EffectsBrowserDock::showHoverFrame()
{
    if (!m_hoverItem)
        return m_hoverTimer->stop();
    const Pick pick = pickOf(m_hoverItem);
    if (pick.transition.isEmpty())
        return m_hoverTimer->stop();
    // Patti'studio: repaint only on a changed sample and reuse it next loop.
    m_hoverFrame = (m_hoverFrame + 1) % 36;
    const auto frame = m_transitionPreview.advance(
        pick.transition, devicePixelRatioF(), m_hoverFrame,
        [&](double t) { return transitionFrame(pick.transition, t); });
    if (frame.isNull())
        return;
    m_hoverItem->setIcon(QIcon(frame));
    if (m_previewMovie == nullptr && m_preview->isVisible()) {
        const QSize box(m_preview->width() - 4, m_preview->height() - 4);
        m_preview->setPixmap(
            frame.scaled(box * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

void EffectsBrowserDock::showLargePreview(const Pick &pick)
{
    if (!m_preview->isVisible())
        return;
    if (m_previewMovie) {
        m_previewMovie->stop();
        m_previewMovie->deleteLater();
        m_previewMovie = nullptr;
    }
    m_preview->setPixmap(QPixmap());
    const QString movie = moviePath(pick.overlay, pick.effect);
    if (!movie.isEmpty()) {
        m_previewMovie = new QMovie(movie, QByteArray(), this);
        const QSize box(m_preview->width() - 4, m_preview->height() - 4);
        m_previewMovie->setScaledSize(QSize(box.height() * 16 / 9, box.height()).boundedTo(
            QSize(box.width(), box.width() * 9 / 16)));
        m_preview->setMovie(m_previewMovie);
        m_previewMovie->start();
    } else if (!pick.sound.isEmpty()) {
        m_preview->setText(tr("%1\nClick to listen. Double-click adds it at the playhead.")
                               .arg(pick.name));
    } else if (!pick.transition.isEmpty()) {
        m_preview->setText(tr("%1\nPut the playhead on a cut, then click to try it.").arg(pick.name));
    } else if (!pick.effect.isEmpty()) {
        QmlMetadata *meta = m_filters->metadata(pick.effect);
        if (meta && meta->isAudio())
            m_preview->setText(tr("%1 is an audio effect: add it and play to hear it.").arg(pick.name));
        else
            m_preview->setText(tr("%1\nClick to try it on the selected clip.").arg(pick.name));
    } else {
        m_preview->setText(tr("Select an effect to see it"));
    }
}

// Click: try it in the player. A tried effect or transition is a normal
// undoable edit; trying another one first takes the last one back.
void EffectsBrowserDock::startTrial(const Pick &pick)
{
    if (!pick.templ.isEmpty()) {
        emit statusMessage(tr("Double-click or drag %1 to add it at the playhead").arg(pick.name));
        return;
    }
    if (!pick.sound.isEmpty()) {
        if (auto elements = qobject_cast<ElementsDock *>(m_stickers))
            elements->previewSound(pick.sound);
        return;
    }
    if (!pick.overlay.isEmpty()) {
        // Owner report 2026-12-11: particles opened alone on black. With a
        // timeline, try them over the video at the playhead instead.
        auto elements = qobject_cast<ElementsDock *>(m_stickers);
        if (!elements)
            return;
        if (!MLT.isMultitrack()) {
            elements->openOverlay(pick.overlay);
            emit statusMessage(tr("%1 is playing in the player: drag it onto a track above your video")
                                   .arg(pick.name));
            return;
        }
        endTrial(false);
        std::unique_ptr<QMimeData> mime(elements->overlayMimeData(pick.overlay));
        if (!mime)
            return;
        auto stack = MAIN.undoStack();
        const int before = stack->index();
        const int start = MAIN.timelineDock()->position();
        const double seconds = 4.0;
        m_trialBusy = true;
        MAIN.timelineDock()->addOverlayAt(QString::fromUtf8(mime->data(Mlt::XmlMimeType)),
                                          start,
                                          qRound(seconds * MLT.profile().fps()));
        m_trialBusy = false;
        if (stack->index() == before)
            return;
        m_trialIndex = stack->index();
        m_trialClock.start();
        m_trialBefore = before;
        m_trial = pick;
        m_trialLabel->setText(tr("Trying <b>%1</b>: removed after it plays unless you keep it")
                                  .arg(pick.name.toHtmlEscaped()));
        m_trialBar->show();
        m_trialTimer->start(qRound(seconds * 1000) + 300);
        LOG_INFO() << "overlay trial" << pick.overlay;
        MAIN.player()->seek(start);
        MAIN.player()->play();
        return;
    }
    if (pick.effect.isEmpty() && pick.transition.isEmpty())
        return;
    QmlMetadata *meta = pick.effect.isEmpty() ? nullptr : m_filters->metadata(pick.effect);
    if (meta && meta->isAudio()) {
        // Audio effects need listening: no quick try.
        showLargePreview(pick);
        return;
    }
    endTrial(false);
    auto stack = MAIN.undoStack();
    const int before = stack->index();
    int start = -1;
    // How long the try plays before it is taken back.
    double seconds = 2.5;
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
        if (attached->isSourceClip()) {
            // Effects on a clip in the Source player are not undo steps, so a
            // try could not be taken back.
            m_trialBusy = false;
            emit statusMessage(tr("Select a clip in the timeline to try the effect on it."));
            return;
        }
        attached->addById(pick.effect);
        if (MLT.isMultitrack() && !MAIN.timelineDock()->selection().isEmpty()) {
            const QPoint clip = MAIN.timelineDock()->selection().first();
            auto info = MAIN.timelineDock()->model()->getClipInfo(clip.y(), clip.x());
            if (info) {
                start = info->start;
                seconds = info->frame_count / qMax(1.0, MLT.profile().fps());
                // Patti'studio: an exit is invisible in the first seconds of a long clip.
                if (pick.effect == "pattistudioGlideOut" || pick.effect == "pattistudioSnapOut"
                    || pick.effect == "pattistudioBlurOut" || pick.effect == "pattistudioFlashOut"
                    || pick.effect == "fadeOutBrightness") {
                    const int tail = qMin(info->frame_count, qRound(3 * MLT.profile().fps()));
                    start += info->frame_count - tail;
                    seconds = tail / qMax(1.0, MLT.profile().fps());
                }
                // Game combos and the time effects (Hit Stop, Speed Ramp,
                // Freeze & Replay) play at the playhead: show them from just
                // before it.
                if (meta
                    && ((meta->type() == QmlMetadata::FilterSet
                         && categoryFor(meta) == tr("Game Combos & Highlights"))
                        || pick.effect == QLatin1String("pattistudioHitStop")
                        || pick.effect == QLatin1String("pattistudioSpeedRamp")
                        || pick.effect == QLatin1String("pattistudioFreezeReplay"))) {
                    start = qMax(info->start,
                                 MAIN.timelineDock()->position() - qRound(MLT.profile().fps()));
                    seconds = 3.0;
                }
            }
        } else if (MLT.producer()) {
            start = 0;
            seconds = MLT.producer()->get_playtime() / qMax(1.0, MLT.profile().fps());
        }
        seconds = qBound(2.0, seconds, 5.0);
    }
    m_trialBusy = false;
    if (stack->index() == before)
        return; // nothing was added
    m_trialIndex = stack->index();
    m_trialClock.start();
    m_trialBefore = before;
    m_trial = pick;
    m_trialLabel->setText(tr("Trying <b>%1</b>: removed after it plays unless you keep it")
                              .arg(pick.name.toHtmlEscaped()));
    m_trialBar->show();
    m_trialTimer->start(qRound(seconds * 1000) + 300);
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
    m_trialTimer->stop();
    m_trialBar->hide();
    if (!keep && stack->index() == index) {
        // A preset can be several undo steps (its effects, a sound): take
        // back all of them.
        m_trialBusy = true;
        while (stack->index() > m_trialBefore && stack->canUndo())
            stack->undo();
        m_trialBusy = false;
        LOG_INFO() << "effect trial removed";
    } else if (keep) {
        rememberPick(m_trial);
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
    rememberPick(pick);
    if (pick.templ == QLatin1String("logo:choose")) {
        const QString current = BrandLogo::path();
        const QString logo = QFileDialog::getOpenFileName(this,
                                                          tr("Choose your logo"),
                                                          current.isEmpty() ? QDir::homePath()
                                                                            : QFileInfo(current).path(),
                                                          tr("Images (*.png *.webp *.jpg *.jpeg)"));
        if (!logo.isEmpty()) {
            BrandLogo::setPath(logo);
            QPixmapCache::remove(QStringLiteral("Patti/card/") + QString::number(devicePixelRatioF())
                                 + '/' + pickKey(pick) + '/' + pick.name + '/' + pick.overlay);
            refreshGrid();
            emit statusMessage(tr("Logo animations now use %1").arg(QFileInfo(logo).fileName()));
        }
        return;
    }
    const QString frame = frameKey(pick);
    if (!frame.isEmpty() && MLT.isMultitrack()) {
        // A clip selected on the timeline gets the frame round it; with no
        // clip selected the frame is its own layer at the playhead.
        const auto selection = MAIN.timelineDock()->selection();
        if (selection.size() == 1 && !isFrameLayer(selection.first())) {
            MAIN.timelineDock()->applyFrameToClip(selection.first().y(), selection.first().x(), frame);
        } else {
            MAIN.timelineDock()->addFrameLayer(frame, MAIN.timelineDock()->position());
        }
        return;
    }
    if (pick.templ.startsWith(QLatin1String("outline:"))) {
        emit statusMessage(tr("Open the timeline to add %1.").arg(pick.name));
        return;
    }
    if (pick.templ.startsWith(QLatin1String("statcard"))) {
        if (MLT.isMultitrack())
            MAIN.timelineDock()->addStatCard(pick.templ.section(':', 1).section('#', 0, 0),
                                             pick.templ.section('#', 1));
        else
            emit statusMessage(tr("Open the timeline to add a stat card."));
        return;
    }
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
            std::unique_ptr<QMimeData> mime(MLT.isMultitrack() ? elements->overlayMimeData(pick.overlay)
                                                               : nullptr);
            if (mime && MAIN.timelineDock()->addOverlayAt(
                            QString::fromUtf8(mime->data(Mlt::XmlMimeType)),
                            MAIN.timelineDock()->position())) {
                emit statusMessage(tr("%1 added above your video at the playhead").arg(pick.name));
            } else {
                elements->openOverlay(pick.overlay);
                emit statusMessage(tr("%1 opened in the player: drag it onto a track above your video")
                                       .arg(pick.name));
            }
        }
        return;
    }
    if (pick.effect.isEmpty())
        return;
    if (pick.effect.startsWith(QLatin1String("Patti'studio Logo ")) && addLogoWithEffect(pick))
        return;
    auto attached = m_filters->attachedModel();
    if (!attached->isProducerSelected()) {
        emit statusMessage(tr("Select a clip first, or drag the effect onto a clip."));
        return;
    }
    if (attached->addById(pick.effect) >= 0)
        emit statusMessage(tr("%1 added").arg(pick.name));
}

bool EffectsBrowserDock::addLogoWithEffect(const Pick &pick)
{
    // Patti'studio: a logo animation on a selected picture animates that
    // picture. Otherwise the owner's logo goes above the video at the
    // playhead with the animation on it (TimelineDock::addLogoWithEffect).
    if (!MLT.isMultitrack())
        return false;
    const auto selection = MAIN.timelineDock()->selection();
    if (selection.size() == 1 && MAIN.timelineDock()->isPictureClip(selection.first().y(), selection.first().x()))
        return false; // a logo clip: the normal path adds the effect to it
    MAIN.timelineDock()->addLogoWithEffect(pick.effect, MAIN.timelineDock()->position());
    return true;
}

QString EffectsBrowserDock::frameKey(const Pick &pick)
{
    if (pick.templ.startsWith(QLatin1String("outline:")))
        return pick.templ;
    static const QStringList frames{"Neon Border", "Electric Border", "Energy Ring"};
    if (!pick.overlay.isEmpty() && frames.contains(QFileInfo(pick.overlay).completeBaseName()))
        return QStringLiteral("overlay:") + pick.overlay;
    return {};
}

bool EffectsBrowserDock::isFrameLayer(const QPoint &clip) const
{
    // A frame layer that is already selected gets another layer, not a
    // frame inside the frame.
    auto producer = MAIN.timelineDock()->producerForClip(clip.y(), clip.x());
    if (!producer.is_valid())
        return true;
    if (producer.is_cut()) {
        Mlt::Producer parent(producer.parent());
        return !qstrcmp(parent.get("mlt_service"), "glaxnimate");
    }
    return !qstrcmp(producer.get("mlt_service"), "glaxnimate");
}

void EffectsBrowserDock::addOutline(const Pick &pick)
{
    // Patti'studio: an electric or neon frame that follows the outline of
    // the selected picture, on a track above it at the playhead.
    auto attached = m_filters->attachedModel();
    Mlt::Producer *producer = attached->isProducerSelected() ? attached->producer() : nullptr;
    QString resource;
    if (producer && producer->is_valid()) {
        resource = QString::fromUtf8(producer->get("resource"));
        if (producer->is_cut()) {
            Mlt::Producer parent(producer->parent());
            resource = QString::fromUtf8(parent.get("resource"));
        }
    }
    if (!MLT.isMultitrack() || resource.isEmpty()) {
        emit statusMessage(tr("Select your logo or picture clip on the timeline first, then add %1.")
                               .arg(pick.name));
        return;
    }
    QString error;
    const QString path = AnimatedOutline::write(resource,
                                                pick.templ.mid(8),
                                                QSize(MLT.profile().width(), MLT.profile().height()),
                                                &error);
    if (path.isEmpty()) {
        emit statusMessage(error);
        return;
    }
    auto elements = qobject_cast<ElementsDock *>(m_stickers);
    std::unique_ptr<QMimeData> mime(elements ? elements->overlayMimeData(path) : nullptr);
    if (mime && MAIN.timelineDock()->addOverlayAt(QString::fromUtf8(mime->data(Mlt::XmlMimeType)),
                                                  MAIN.timelineDock()->position())) {
        emit statusMessage(tr("%1 added above your video at the playhead. It lines up with the "
                              "picture where the picture fills the frame unmoved.")
                               .arg(pick.name));
    } else {
        emit statusMessage(tr("Could not add %1 to the timeline.").arg(pick.name));
    }
}

void EffectsBrowserDock::dragPick(const Pick &pick, QWidget *source)
{
    const QString frame = frameKey(pick);
    if (!pick.templ.isEmpty() && frame.isEmpty()) {
        applyPick(pick); // a template opens its editor
        return;
    }
    QMimeData *mime = nullptr;
    auto elements = qobject_cast<ElementsDock *>(m_stickers);
    if (!frame.isEmpty()) {
        // Patti'studio: dropped on a clip it frames that clip; dropped
        // beside the clips it is its own layer (TimelineDock::applyFrameAt).
        mime = new QMimeData;
        mime->setData(FrameEffect::kMime, frame.toUtf8());
    } else if (!pick.overlay.isEmpty() && elements) {
        mime = elements->overlayMimeData(pick.overlay);
    } else if (!pick.sound.isEmpty() && elements) {
        mime = elements->soundMimeData(pick.sound);
    } else if (!pick.effect.isEmpty()) {
        mime = new QMimeData;
        mime->setData(kFilterMime, pick.effect.toUtf8());
    } else if (!pick.transition.isEmpty()) {
        // Dropped on the timeline, it goes on the cut nearest the drop.
        mime = new QMimeData;
        mime->setData("application/x-pattistudio-transition", pick.transition.toUtf8());
    }
    if (!mime)
        return;
    auto drag = new QDrag(source);
    drag->setMimeData(mime);
    if (drag->exec(Qt::CopyAction) != Qt::IgnoreAction)
        rememberPick(pick);
}

QString EffectsBrowserDock::pickKey(const Pick &pick)
{
    if (!pick.templ.isEmpty())
        return "x:" + pick.templ;
    if (!pick.effect.isEmpty())
        return "e:" + pick.effect;
    if (!pick.transition.isEmpty())
        return "t:" + pick.transition;
    if (!pick.overlay.isEmpty())
        return "o:" + QFileInfo(pick.overlay).completeBaseName();
    if (!pick.sound.isEmpty())
        return "s:" + QFileInfo(pick.sound).completeBaseName();
    return {};
}

EffectsBrowserDock::Pick EffectsBrowserDock::pickFromKey(const QString &key) const
{
    Pick pick;
    const QString value = key.mid(2);
    if (key == QLatin1String("x:logo:choose")) {
        pick.templ = value;
        pick.name = tr("My Logo");
    } else if (key.startsWith(QLatin1String("x:outline:"))) {
        pick.templ = value;
        pick.name = AnimatedOutline::styleFor(value.mid(8)).name;
    } else if (key.startsWith(QLatin1String("x:statcard"))) {
        pick.templ = value;
        pick.name = tr("Stat Card (How Good Is It)");
        for (const auto &theme : StatCard::themes()) {
            if (value == QStringLiteral("statcard:") + theme.first)
                pick.name = tr("Stat Card: %1").arg(theme.second);
            if (value == QStringLiteral("statcard:") + theme.first + "#scoreboard")
                pick.name = tr("%1 Scoreboard").arg(theme.second);
        }
        for (const auto &kind : StatCard::kinds())
            if (value == QStringLiteral("statcard#") + kind.first)
                pick.name = kind.second;
    } else if (key.startsWith("e:")) {
        for (const auto &entry : std::as_const(m_entries)) {
            if (entry.id == value) {
                pick.effect = value;
                pick.name = entry.name;
                break;
            }
        }
    } else if (key.startsWith("t:")) {
        for (const auto &style : TimelineDock::transitionStyles()) {
            if (style.first == value) {
                pick.transition = style.first;
                pick.name = style.second;
                break;
            }
        }
    } else if (key.startsWith("o:") || key.startsWith("s:")) {
        const bool overlay = key.startsWith("o:");
        for (const auto &path : std::as_const(overlay ? m_overlays : m_sounds)) {
            if (QFileInfo(path).completeBaseName() == value) {
                (overlay ? pick.overlay : pick.sound) = path;
                pick.name = value;
                break;
            }
        }
    }
    return pick;
}

// Patti'studio: add the last used effect, transition, overlay or sound again,
// for editors who put the same punch-in or whoosh on cut after cut.
void EffectsBrowserDock::repeatLastPick()
{
    if (m_entries.isEmpty())
        rebuild(); // the browser was never opened this session
    const QStringList recent = QSettings().value(kRecentKey).toStringList();
    const Pick pick = recent.isEmpty() ? Pick() : pickFromKey(recent.first());
    if (pick.isEmpty()) {
        emit statusMessage(tr("Add an effect first, then repeat it with Ctrl+Alt+E."));
        return;
    }
    applyPick(pick);
}

void EffectsBrowserDock::repeatLastPickOnMarkers()
{
    if (!MLT.isMultitrack()) {
        emit statusMessage(tr("Open the timeline first."));
        return;
    }
    if (m_entries.isEmpty())
        rebuild();
    const QStringList recent = QSettings().value(kRecentKey).toStringList();
    const Pick pick = recent.isEmpty() ? Pick() : pickFromKey(recent.first());
    auto attached = m_filters->attachedModel();
    const bool hit = !pick.effect.isEmpty() && attached->isPlayheadPreset(pick.effect);
    if (!hit && pick.sound.isEmpty()) {
        emit statusMessage(tr("Add a hit effect (for example Impact Frame, Flash Zoom In or Hype "
                              "Word) or a sound first; it is then repeated on every marker."));
        return;
    }
    auto timeline = MAIN.timelineDock();
    const auto selection = timeline->selection();
    if (selection.size() != 1 || (hit && !attached->isProducerSelected())) {
        emit statusMessage(tr("Select one clip in the timeline first."));
        return;
    }
    auto info = timeline->model()->getClipInfo(selection.first().y(), selection.first().x());
    if (!info)
        return;
    QList<int> positions;
    for (const auto &m : timeline->markersModel()->getMarkers()) {
        if (m.start >= info->start && m.start < info->start + info->frame_count
            && !positions.contains(m.start))
            positions << m.start;
    }
    std::sort(positions.begin(), positions.end());
    constexpr int kMaxMarkers = 200;
    if (positions.isEmpty()) {
        emit statusMessage(tr("No markers inside the selected clip (try Timeline > Markers > Mark "
                              "Beats first)."));
        return;
    }
    if (positions.size() > kMaxMarkers)
        positions = positions.mid(0, kMaxMarkers);
    endTrial(false);
    MAIN.undoStack()->beginMacro(tr("%1 on every marker").arg(pick.name));
    for (const int position : std::as_const(positions)) {
        if (hit) {
            attached->setComboAnchor(position);
            attached->addById(pick.effect);
        } else {
            timeline->addComboSound(pick.sound, position);
        }
    }
    MAIN.undoStack()->endMacro();
    emit statusMessage(tr("%1 added on %2 markers").arg(pick.name).arg(positions.size()));
}

void EffectsBrowserDock::rememberPick(const Pick &pick)
{
    const QString key = pickKey(pick);
    if (key.isEmpty())
        return;
    QSettings settings;
    QStringList recent = settings.value(kRecentKey).toStringList();
    recent.removeAll(key);
    recent.prepend(key);
    while (recent.size() > kRecentMax)
        recent.removeLast();
    settings.setValue(kRecentKey, recent);
}

void EffectsBrowserDock::requestPreview()
{
    if (!m_list->isVisible())
        return;
    // The list view shows the same ready-made previews as the cards.
    const Pick pick = pickOf(m_list->currentItem());
    showLargePreview(pick);
    if (!pick.sound.isEmpty())
        if (auto elements = qobject_cast<ElementsDock *>(m_stickers))
            elements->previewSound(pick.sound);
}
