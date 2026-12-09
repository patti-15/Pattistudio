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

#include "Logger.h"
#include "controllers/filtercontroller.h"
#include "models/attachedfiltersmodel.h"
#include "models/metadatamodel.h"
#include "qmltypes/qmlmetadata.h"
#include "settings.h"
#include "widgets/flowlayout.h"

#include <QApplication>
#include <algorithm>
#include <QButtonGroup>
#include <QDrag>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QMouseEvent>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

static const char *kFilterMime = "application/x-pattistudio-filter";
static const int kIdRole = Qt::UserRole + 1;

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
    QStringList result{tr("All")};
    for (const auto &rule : rules())
        result << tr(rule.category);
    result << tr("Other") << tr("Audio") << tr("Stickers");
    return result;
}

QString EffectsBrowserDock::categoryFor(const QmlMetadata *meta)
{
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

    // Kind chips: one row that wraps, the current kind in red.
    auto chips = new QWidget(content);
    auto flow = new FlowLayout(chips, 0, 4, 4);
    m_chips = new QButtonGroup(this);
    m_chips->setExclusive(true);
    for (const auto &name : categories()) {
        auto chip = new QToolButton(chips);
        chip->setText(name);
        chip->setCheckable(true);
        chip->setAutoRaise(false);
        chip->setStyleSheet(
            "QToolButton { background: #26262b; color: #c8c8d0; border: 1px solid #34343a;"
            " border-radius: 11px; padding: 3px 10px; font-size: 11px; }"
            " QToolButton:hover { background: #303036; }"
            " QToolButton:checked { background: #c8102e; color: white; border-color: #e01f3d; }");
        flow->addWidget(chip);
        m_chips->addButton(chip);
        connect(chip, &QToolButton::clicked, this, [this, name]() { showCategory(name); });
    }
    layout->addWidget(chips);

    m_search = new QLineEdit(content);
    m_search->setPlaceholderText(tr("Search effects"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, [this]() { refreshList(); });
    layout->addWidget(m_search);

    m_stack = new QStackedWidget(content);
    auto listPage = new QWidget(m_stack);
    auto listLayout = new QVBoxLayout(listPage);
    listLayout->setContentsMargins(0, 0, 0, 0);
    m_list = new QListWidget(listPage);
    m_list->setObjectName("effectsBrowserList");
    m_list->setUniformItemSizes(true);
    m_list->setSpacing(1);
    m_list->setStyleSheet("QListWidget#effectsBrowserList { border: none; background: transparent; }"
                          " QListWidget#effectsBrowserList::item { padding: 6px 8px;"
                          " border-radius: 4px; }"
                          " QListWidget#effectsBrowserList::item:hover { background: #26262b; }"
                          " QListWidget#effectsBrowserList::item:selected { background: #3a1018;"
                          " color: white; }");
    m_list->viewport()->installEventFilter(this);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &EffectsBrowserDock::applyItem);
    listLayout->addWidget(m_list, 1);
    m_hint = new QLabel(tr("Drag an effect onto a clip in the timeline, or select a clip and "
                           "double-click an effect."),
                        listPage);
    m_hint->setWordWrap(true);
    m_hint->setStyleSheet("color: #8a8a92; font-size: 11px;");
    listLayout->addWidget(m_hint);
    m_stack->addWidget(listPage);
    if (m_stickers) {
        // The Stickers library lives inside this panel now; its own title bar
        // is not needed.
        m_stickers->setParent(m_stack);
        m_stickers->setFeatures(QDockWidget::NoDockWidgetFeatures);
        m_stickers->setTitleBarWidget(new QWidget(m_stickers));
        m_stickers->setFloating(false);
        m_stack->addWidget(m_stickers);
        m_stickers->show();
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

    showCategory(tr("All"));
}

void EffectsBrowserDock::showEvent(QShowEvent *event)
{
    QDockWidget::showEvent(event);
    if (m_entries.isEmpty())
        rebuild();
}

void EffectsBrowserDock::rebuild()
{
    m_entries.clear();
    auto model = m_filters->metadataModel();
    QSet<QString> seen;
    for (int i = 0; i < model->sourceRowCount(); ++i) {
        const QmlMetadata *meta = model->getFromSource(i);
        if (!meta || meta->type() != QmlMetadata::Filter || meta->isHidden()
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

void EffectsBrowserDock::showCategory(const QString &category)
{
    m_category = category;
    for (auto button : m_chips->buttons()) {
        if (button->text() == category)
            button->setChecked(true);
    }
    const bool stickers = category == tr("Stickers") && m_stickers;
    m_stack->setCurrentIndex(stickers ? 1 : 0);
    m_search->setVisible(!stickers);
    if (!stickers)
        refreshList();
}

void EffectsBrowserDock::showStickers()
{
    showCategory(tr("Stickers"));
}

void EffectsBrowserDock::refreshList()
{
    m_list->clear();
    const QString search = m_search->text().trimmed().toLower();
    const bool all = m_category == tr("All");
    for (const auto &entry : std::as_const(m_entries)) {
        if (!all && entry.category != m_category)
            continue;
        if (!search.isEmpty() && !entry.name.toLower().contains(search)
            && !entry.keywords.contains(search))
            continue;
        auto item = new QListWidgetItem(entry.name, m_list);
        item->setToolTip(entry.category);
        item->setData(kIdRole, entry.id);
    }
}

void EffectsBrowserDock::applyItem(QListWidgetItem *item)
{
    if (!item)
        return;
    auto attached = m_filters->attachedModel();
    if (!attached->isProducerSelected()) {
        emit statusMessage(tr("Select a clip first, or drag the effect onto a clip."));
        return;
    }
    if (attached->addById(item->data(kIdRole).toString()) >= 0)
        emit statusMessage(tr("%1 added").arg(item->text()));
}

bool EffectsBrowserDock::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_list->viewport()) {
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
    if (!item)
        return;
    auto mime = new QMimeData;
    mime->setData(kFilterMime, item->data(kIdRole).toString().toUtf8());
    auto drag = new QDrag(m_list);
    drag->setMimeData(mime);
    drag->exec(Qt::CopyAction);
}
