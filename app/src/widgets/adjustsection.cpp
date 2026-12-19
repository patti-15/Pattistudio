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

#include "adjustsection.h"

#include "Logger.h"
#include "docks/timelinedock.h"
#include "shotcut_mlt_properties.h"
#include "widgets/scrubbyspinbox.h"
#include "controllers/filtercontroller.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/attachedfiltersmodel.h"
#include "qmltypes/qmlfilter.h"
#include "settings.h"

#include <QtWidgets>

static bool s_open[2] = {false, false}; // per kind, for this session

static QDoubleSpinBox *makeAdjustBox(double min, double max, const QString &suffix)
{
    auto box = new QDoubleSpinBox;
    box->setRange(min, max);
    box->setDecimals(1);
    box->setSuffix(suffix);
    box->setButtonSymbols(QAbstractSpinBox::NoButtons);
    box->setKeyboardTracking(false);
    box->setAlignment(Qt::AlignRight);
    box->setStyleSheet("QDoubleSpinBox { color: #ff6b7d; background: transparent; border: none;"
                       " border-bottom: 1px dotted #6a6a72; min-width: 64px; }"
                       " QDoubleSpinBox:focus { background: #121214; border-bottom: 1px solid #e01f3d; }");
    ScrubbySpinBox::install(box);
    return box;
}

// The id Effect Controls uses: shotcut:filter, or mlt_service when that is empty.
static QString filterId(Mlt::Service &service)
{
    const QString id = QString::fromUtf8(service.get("shotcut:filter"));
    return id.isEmpty() ? QString::fromUtf8(service.get("mlt_service")) : id;
}

static void setValue(QObject *filter, const char *name, double value)
{
    static_cast<QmlFilter *>(filter)->set(QString::fromLatin1(name), value);
}

AdjustSection::AdjustSection(Kind kind, Mlt::Producer &producer, QWidget *parent)
    : QWidget(parent)
    , m_kind(kind)
    , m_producer(producer)
{
    m_toggle = new QToolButton;
    m_toggle->setText(kind == Color ? tr("Color") : tr("Audio"));
    m_toggle->setCheckable(true);
    m_toggle->setChecked(s_open[kind]);
    m_toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_toggle->setArrowType(s_open[kind] ? Qt::DownArrow : Qt::RightArrow);
    m_toggle->setAutoRaise(true);
    m_toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_toggle->setStyleSheet("QToolButton { font-weight: bold; border: none;"
                            " border-bottom: 1px solid #3a3a40; padding: 4px 0; text-align: left; }");

    m_body = new QWidget;
    auto grid = new QGridLayout(m_body);
    grid->setContentsMargins(12, 4, 4, 4);
    grid->setHorizontalSpacing(10);
    grid->setColumnStretch(2, 1);
    m_note = new QLabel(tr("Animated values: change them in Effect Controls."));
    m_note->setStyleSheet("color: #9a9aa2;");
    m_note->setWordWrap(true);

    if (kind == Color) {
        addRow(tr("Brightness"), "brightness", {"level"}, 0, 200, 100, " %",
               [](Mlt::Filter &f) { return f.get_double("level") * 100.0; },
               [](QObject *f, double v) { setValue(f, "level", v / 100.0); });
        // Same mapping as the Contrast filter's own panel: 50 % is unchanged.
        addRow(tr("Contrast"), "contrast", {"gain_r", "gamma_r"}, 0, 100, 50, " %",
               [](Mlt::Filter &f) { return f.get_double("gain_r") / 2.0 * 100.0; },
               [](QObject *f, double v) {
                   const double x = v / 100.0;
                   for (auto p : {"gamma_r", "gamma_g", "gamma_b"})
                       setValue(f, p, (1.0 - x) * 2.0);
                   for (auto p : {"gain_r", "gain_g", "gain_b"})
                       setValue(f, p, x * 2.0);
               });
        // frei0r.saturat0r: 0.125 is unchanged (100 %).
        addRow(tr("Saturation"), "frei0r.saturat0r", {"0"}, 0, 300, 100, " %",
               [](Mlt::Filter &f) { return f.get_double("0") * 800.0; },
               [](QObject *f, double v) { setValue(f, "0", v / 800.0); });
    } else {
        addRow(tr("Volume"), "audioGain", {"level"}, -70, 24, 0, " dB",
               [](Mlt::Filter &f) { return f.get_double("level"); },
               [](QObject *f, double v) { setValue(f, "level", v); });
    }
    for (int i = 0; i < m_rows.size(); ++i) {
        grid->addWidget(new QLabel(m_rows[i].label), i, 0);
        grid->addWidget(m_rows[i].box, i, 1);
    }
    // Patti'studio: share the existing Gain / Volume automation curve.
    if (kind == Audio && m_producer.get(kMultitrackItemProperty)) {
        auto controls = new QHBoxLayout;
        auto button = [controls](QString text, QString hint) {
            auto b = new QToolButton;
            b->setText(text);
            b->setToolTip(hint);
            b->setFocusPolicy(Qt::NoFocus);
            controls->addWidget(b);
            return b;
        };
        m_previous = button("‹", tr("Previous volume keyframe"));
        m_key = button("◇", tr("Add or remove volume keyframe at playhead"));
        m_next = button("›", tr("Next volume keyframe"));
        controls->addStretch();
        grid->addLayout(controls, 0, 2);
        connect(m_key, &QToolButton::clicked, this, [this]() { editVolume(true); });
        for (auto b : {m_previous, m_next})
            connect(b, &QToolButton::clicked, this, [b]() {
                MAIN.timelineDock()->setPosition(b->property("frame").toInt());
            });
        connect(MAIN.timelineDock(), &TimelineDock::positionChanged, this, [this]() {
            if (isVisible() && m_body->isVisible())
                reload();
        });
    }
    grid->addWidget(m_note, m_rows.size(), 0, 1, 3);
    m_body->setVisible(s_open[kind]);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 2, 6, 2);
    layout->setSpacing(2);
    layout->addWidget(m_toggle);
    layout->addWidget(m_body);

    connect(m_toggle, &QToolButton::toggled, this, [this](bool open) {
        s_open[m_kind] = open;
        m_toggle->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
        m_body->setVisible(open);
        if (open) reload();
    });
    if (auto model = MAIN.filterController()->attachedModel())
        connect(model, &AttachedFiltersModel::changed, this, &AdjustSection::reload);
    connect(MAIN.filterController(), &FilterController::filterChanged, this, [this]() { reload(); });
    // Undo / redo (Ctrl+Z) changes the filter without a filterChanged signal:
    // read the numbers again after every step of the undo stack.
    connect(MAIN.undoStack(), &QUndoStack::indexChanged, this, [this]() {
        QTimer::singleShot(0, this, &AdjustSection::reload);
    });
    reload();
}

void AdjustSection::addRow(const QString &label,
                           const QString &filterId,
                           const QStringList &properties,
                           double min,
                           double max,
                           double defaultValue,
                           const QString &suffix,
                           std::function<double(Mlt::Filter &)> read,
                           std::function<void(QObject *, double)> write)
{
    Row row;
    row.label = label;
    row.filterId = filterId;
    row.properties = properties;
    row.defaultValue = defaultValue;
    row.read = read;
    row.write = write;
    row.box = makeAdjustBox(min, max, suffix);
    const int index = m_rows.size();
    connect(row.box, &QDoubleSpinBox::editingFinished, this, [this, index]() { apply(index); });
    m_rows.append(row);
}

Mlt::Filter *AdjustSection::findFilter(const QString &id) const
{
    auto &producer = const_cast<Mlt::Producer &>(m_producer);
    for (int i = 0; i < producer.filter_count(); ++i) {
        Mlt::Filter *f = producer.filter(i);
        if (f && f->is_valid() && filterId(*f) == id)
            return f;
        delete f;
    }
    return nullptr;
}

void AdjustSection::reload()
{
    if (m_loading)
        return;
    m_loading = true;
    bool anyAnimated = false;
    for (auto &row : m_rows) {
        double value = row.defaultValue;
        bool animated = false;
        QScopedPointer<Mlt::Filter> filter(findFilter(row.filterId));
        if (filter) {
            for (const auto &p : row.properties)
                animated = animated
                           || QString::fromUtf8(filter->get(p.toUtf8().constData())).contains('=');
            if (filter->get(row.properties.first().toUtf8().constData()))
                value = row.read(*filter);
        }
        if (m_key) {
            const int start = m_producer.get_int(kPlaylistStartProperty);
            const int in = m_producer.get(kFilterInProperty) ? m_producer.get_int(kFilterInProperty)
                                                            : m_producer.get_in();
            const int out = m_producer.get(kFilterOutProperty) ? m_producer.get_int(kFilterOutProperty)
                                                              : m_producer.get_out();
            const bool bounded = filter && (filter->get_in() || filter->get_out());
            const int origin = start + (bounded ? filter->get_in() - in : 0);
            const int length = bounded ? filter->get_out() - filter->get_in() + 1 : out - in + 1;
            const int now = MAIN.timelineDock()->position();
            const int frame = now - origin;
            if (animated)
                value = filter->anim_get_double("level", qBound(0, frame, qMax(0, length - 1)), length);
            Mlt::Animation anim(animated ? filter->get_animation("level") : nullptr);
            const bool valid = anim.is_valid() && anim.key_count() > 0;
            const bool inside = frame >= 0 && frame < length && now >= start && now <= start + out - in;
            int prev = -1, next = -1;
            const bool hasPrev = valid && !anim.previous_key(frame - 1, prev);
            const bool hasNext = valid && !anim.next_key(frame + 1, next);
            m_previous->setEnabled(hasPrev && prev < frame && origin + prev >= start);
            m_next->setEnabled(hasNext && next > frame && origin + next <= start + out - in);
            m_previous->setProperty("frame", origin + prev);
            m_next->setProperty("frame", origin + next);
            m_key->setText(inside && valid && anim.is_key(frame) ? "◆" : "◇");
            m_key->setEnabled(inside && !Settings.playerGPU());
            row.box->setEnabled((!animated || inside) && !Settings.playerGPU());
            row.box->setValue(value);
            row.box->setProperty("loadedValue", row.box->value());
            continue;
        }
        row.box->setValue(value);
        row.box->setEnabled(!animated && !Settings.playerGPU());
        anyAnimated = anyAnimated || animated;
    }
    m_note->setVisible(anyAnimated);
    m_loading = false;
}

void AdjustSection::apply(int index)
{
    if (m_loading || index < 0 || index >= m_rows.size())
        return;
    auto model = MAIN.filterController()->attachedModel();
    if (!model || !model->producer() || !model->producer()->is_valid())
        return;
    const Row row = m_rows[index];
    const double value = row.box->value();
    if (m_key) {
        if (value != row.box->property("loadedValue").toDouble())
            editVolume(false);
        return;
    }
    const bool existed = !QScopedPointer<Mlt::Filter>(findFilter(row.filterId)).isNull();
    if (!existed && qFuzzyCompare(value + 1000.0, row.defaultValue + 1000.0))
        return; // nothing to change
    // Select the clip's existing filter, or add one. (addById would add a
    // second copy of filters that allow several, and the new copy's panel
    // then reset the value: owner report, Opacity jumped back to 100 %.)
    const int existingRow = existed ? model->rowForId(row.filterId) : -1;
    if (existingRow >= 0)
        MAIN.filterController()->setCurrentFilter(existingRow);
    else
        model->addById(row.filterId);
    auto write = [this, row, value]() {
        QmlFilter *filter = MAIN.filterController()->currentFilter();
        if (!filter || filterId(filter->service()) != row.filterId) {
            LOG_WARNING() << "AdjustSection: filter is not selected" << row.filterId;
            reload();
            return;
        }
        filter->startUndoParameterCommand(m_toggle->text());
        row.write(filter, value);
        filter->endUndoCommand();
        reload();
    };
    // A new filter's own panel sets its defaults when it opens; write after it.
    if (existingRow >= 0)
        write();
    else
        QTimer::singleShot(700, this, write);
}

void AdjustSection::editVolume(bool toggle)
{
    if (m_loading || Settings.playerGPU())
        return;
    auto controller = MAIN.filterController();
    auto model = controller->attachedModel();
    if (!model || !model->producer() || model->producer()->get_service() != m_producer.get_service())
        return;
    const double value = m_rows.first().box->value();
    const int in = m_producer.get(kFilterInProperty) ? m_producer.get_int(kFilterInProperty)
                                                    : m_producer.get_in();
    const int local = MAIN.timelineDock()->position() - m_producer.get_int(kPlaylistStartProperty);
    int row = model->rowForId("audioGain");
    const bool created = row < 0;
    if (created)
        row = model->addById("audioGain");
    if (row < 0)
        return;
    controller->setCurrentFilter(row);
    auto f = controller->currentFilter();
    QScopedPointer<Mlt::Filter> target(findFilter("audioGain"));
    if (!f || !target || f->service().get_service() != target->get_service())
        return;
    if (f->animateIn() || f->animateOut()) {
        MAIN.showStatusMessage(tr("Edit the volume fade in Effect Controls."));
        reload();
        return;
    }
    const int frame = local + in - f->in();
    if (created)
        f->setIsNew(false);
    const bool animated = f->keyframeCount("level") > 0;
    if ((animated || toggle) && (frame < 0 || frame >= f->duration()))
        return;
    {
        QScopedValueRollback<bool> guard(m_loading, true);
        f->startUndoParameterCommand(tr("Volume"));
        Mlt::Animation anim(f->service().get_animation("level"));
        if (toggle && animated && anim.is_key(frame)) {
            if (anim.key_count() > 1) {
                anim.remove(frame);
                anim.interpolate();
                f->updateUndoCommand("level");
                emit f->changed("level");
            } else {
                Mlt::Properties number;
                number.set("value", value);
                f->set("level", QString::fromUtf8(number.get("value")));
            }
        } else {
            f->set("level", value, animated || toggle ? frame : -1);
        }
        f->endUndoCommand();
    }
    reload();
}
