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

#include "transformsection.h"

#include "docks/timelinedock.h"
#include "shotcut_mlt_properties.h"
#include "widgets/timespinbox.h"
#include <cfloat>
#include "widgets/scrubbyspinbox.h"
#include "controllers/filtercontroller.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/attachedfiltersmodel.h"
#include "qmltypes/qmlfilter.h"
#include "settings.h"

#include <QtWidgets>

static const char *kRectProperty = "transition.rect";
static const char *kRotateProperty = "transition.fix_rotate_x";
static const char *kFilterId = "affineSizePosition";

static QDoubleSpinBox *makeBox(double min, double max, int decimals, const QString &suffix)
{
    auto box = new QDoubleSpinBox;
    box->setRange(min, max);
    box->setDecimals(decimals);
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

TransformSection::TransformSection(Mlt::Producer &producer, QWidget *parent)
    : QWidget(parent)
    , m_producer(producer)
{
    const double w = MLT.profile().width();
    const double h = MLT.profile().height();
    m_x = makeBox(-10 * w, 10 * w, 1, QString());
    m_y = makeBox(-10 * h, 10 * h, 1, QString());
    m_scale = makeBox(1, 1000, 1, " %");
    m_rotation = makeBox(-3600, 3600, 1, QString::fromUtf8(" °"));
    m_opacity = new QSlider(Qt::Horizontal);
    m_opacity->setRange(0, 100);
    m_opacityLabel = new QLabel;
    m_opacityLabel->setMinimumWidth(48);
    m_opacityLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_note = new QLabel;
    m_note->setStyleSheet("color: #aaaab2;");
    m_note->setWordWrap(true);

    // Patti'studio: use the same clip clock and affine tracks as Effect Controls.
    auto title = new QHBoxLayout;
    title->addWidget(new QLabel(tr("<b>Transform</b>")), 1);
    title->addWidget(new QLabel(tr("Clip time")));
    m_time = new TimeSpinBox;
    m_time->setKeyboardTracking(false);
    m_time->setToolTip(tr("Time from the start of this clip. Enter a time to seek."));
    title->addWidget(m_time);
    connect(m_time, &QSpinBox::valueChanged, this, &TransformSection::seek);

    auto grid = new QGridLayout;
    grid->setContentsMargins(0, 4, 0, 4);
    grid->setHorizontalSpacing(4);
    grid->setColumnStretch(2, 1);
    grid->setColumnStretch(3, 1);
    grid->addWidget(m_x, Position, 2);
    grid->addWidget(m_y, Position, 3);
    grid->addWidget(m_scale, Scale, 2);
    grid->addWidget(m_rotation, Rotation, 2);
    auto opacityRow = new QHBoxLayout;
    opacityRow->addWidget(m_opacity, 1);
    opacityRow->addWidget(m_opacityLabel);
    grid->addLayout(opacityRow, Opacity, 2, 1, 2);

    QIcon stopwatch;
    for (auto state : {QIcon::Off, QIcon::On}) {
        QPixmap pixmap(32, 32);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(state == QIcon::On ? "#60bbff" : "#cccdd3"),
                            2.6, Qt::SolidLine, Qt::RoundCap));
        painter.drawEllipse(QPoint(16, 18), 11, 11);
        painter.drawLine(13, 2, 19, 2);
        painter.drawLine(16, 3, 16, 6);
        painter.drawLine(24, 9, 27, 6);
        painter.drawLine(16, 18, 20, 13);
        painter.end();
        stopwatch.addPixmap(pixmap, QIcon::Normal, state);
    }

    const QString names[] = {tr("Position"), tr("Scale"), tr("Rotation"), tr("Opacity")};
    for (Channel c : {Position, Scale, Rotation, Opacity}) {
        auto &row = m_rows[c];
        grid->addWidget(new QLabel(names[c]), c, 1);
        auto button = [&](int column, const QString &text, const QString &tip) {
            auto b = new QToolButton;
            b->setText(text);
            b->setAccessibleName(names[c] + " " + tip);
            b->setToolTip(tip);
            b->setFixedSize(21, 22);
            b->setStyleSheet("QToolButton { border: none; color: #cccdd3; font-size: 15px; }"
                             "QToolButton:hover { background: #393941; border-radius: 3px; }"
                             "QToolButton:checked { color: #60bbff; }"
                             "QToolButton:disabled { color: #616169; }");
            grid->addWidget(b, c, column);
            return b;
        };
        row.clock = button(0, {}, tr("Toggle animation"));
        row.clock->setIcon(stopwatch);
        row.clock->setIconSize(QSize(16, 16));
        row.clock->setCheckable(true);
        row.previous = button(4, "‹", tr("Previous keyframe"));
        row.diamond = button(5, "◇", tr("Add or remove a keyframe. Right-click a key for easing."));
        row.diamond->setCheckable(true);
        row.next = button(6, "›", tr("Next keyframe"));
        connect(row.previous, &QToolButton::clicked, this, [this, c] { seek(m_rows[c].before); });
        connect(row.next, &QToolButton::clicked, this, [this, c] { seek(m_rows[c].after); });
        connect(row.diamond, &QToolButton::clicked, this, [this, c] { apply(c, ToggleKey); });
        connect(row.clock, &QToolButton::clicked, this, [this, c] {
            if (!m_rows[c].animated) {
                apply(c, ToggleKey);
                return;
            }
            m_rows[c].clock->setChecked(true);
            const auto msg = c == Rotation
                ? tr("Remove all Rotation keys and keep the current angle?")
                : tr("Remove all shared Position, Scale and Opacity keys and keep the current values?");
            if (QMessageBox::question(this, tr("Disable animation"), msg,
                                      QMessageBox::Yes | QMessageBox::Cancel,
                                      QMessageBox::Cancel) == QMessageBox::Yes)
                apply(c, Freeze);
        });
        row.diamond->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(row.diamond, &QWidget::customContextMenuRequested, this, [this, c](QPoint p) {
            if (!m_rows[c].keyed)
                return;
            QMenu menu(this);
            auto move = menu.addAction(tr("Move keyframe…"));
            menu.addSection(tr("Transition to next key"));
            menu.addAction(tr("Linear"))->setData(mlt_keyframe_linear);
            menu.addAction(tr("Hold"))->setData(mlt_keyframe_discrete);
            menu.addAction(tr("Ease in"))->setData(mlt_keyframe_sinusoidal_in);
            menu.addAction(tr("Ease out"))->setData(mlt_keyframe_sinusoidal_out);
            menu.addAction(tr("Ease in and out"))->setData(mlt_keyframe_sinusoidal_in_out);
            for (auto action : menu.actions()) {
                if (action->data().isValid()) {
                    action->setCheckable(true);
                    action->setChecked(action->data().toInt() == m_rows[c].curve);
                }
            }
            const int frame = clipFrame();
            if (auto choice = menu.exec(m_rows[c].diamond->mapToGlobal(p))) {
                if (frame != clipFrame())
                    return;
                if (choice == move)
                    moveKey(c);
                else
                    apply(c, ChangeCurve, choice->data().toInt());
            }
        });
    }
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 2);
    layout->setSpacing(2);
    layout->addLayout(title);
    layout->addLayout(grid);
    layout->addWidget(m_note);

    auto bind = [this](QDoubleSpinBox *box, Channel c) {
        connect(box, &QDoubleSpinBox::editingFinished, this, [this, box, c] {
            if (box->value() != box->property("loadedValue").toDouble())
                apply(c);
        });
    };
    bind(m_x, Position);
    bind(m_y, Position);
    bind(m_scale, Scale);
    bind(m_rotation, Rotation);
    connect(m_opacity, &QSlider::valueChanged, this, [this](int v) {
        m_opacityLabel->setText(QStringLiteral("%1 %").arg(v));
        if (!m_loading && !m_opacity->isSliderDown())
            apply(Opacity);
    });
    connect(m_opacity, &QSlider::sliderReleased, this, [this] { apply(Opacity); });
    connect(MAIN.timelineDock(), &TimelineDock::positionChanged, this, [this] {
        const int frame = clipFrame();
        if (m_animated || (frame >= m_first && frame <= m_last) != m_inside) {
            reload();
        } else {
            QSignalBlocker blocker(m_time);
            m_time->setValue(frame);
        }
    });
    if (auto model = MAIN.filterController()->attachedModel())
        connect(model, &AttachedFiltersModel::changed, this, &TransformSection::reload);
    connect(MAIN.filterController(), &FilterController::filterChanged, this, [this]() { reload(); });
    // Undo / redo (Ctrl+Z) changes the filter without a filterChanged signal:
    // read the numbers again after every step of the undo stack.
    connect(MAIN.undoStack(), &QUndoStack::indexChanged, this, [this]() {
        QTimer::singleShot(0, this, &TransformSection::reload);
    });
    reload();
}

Mlt::Filter *TransformSection::findFilter() const
{
    for (int i = 0; i < const_cast<Mlt::Producer &>(m_producer).filter_count(); ++i) {
        Mlt::Filter *f = const_cast<Mlt::Producer &>(m_producer).filter(i);
        if (f && f->is_valid() && QString::fromUtf8(f->get("shotcut:filter")) == kFilterId)
            return f;
        delete f;
    }
    return nullptr;
}

int TransformSection::clipIn()
{
    return m_producer.get(kFilterInProperty) ? m_producer.get_int(kFilterInProperty)
                                              : m_producer.get_in();
}

int TransformSection::clipFrame()
{
    return MAIN.timelineDock()->position() - m_producer.get_int(kPlaylistStartProperty);
}

void TransformSection::seek(int frame)
{
    if (frame >= 0 && frame <= m_time->maximum())
        MAIN.timelineDock()->setPosition(m_producer.get_int(kPlaylistStartProperty) + frame);
}

// Patti'studio: sample the full rectangle. Reconstructing it from the rounded
// spin boxes would change opacity and aspect ratio on unrelated edits.
static mlt_rect sampleRect(Mlt::Properties &service, int frame, int length)
{
    const double w = MLT.profile().width(), h = MLT.profile().height();
    const QByteArray raw(service.get(kRectProperty));
    if (raw.isEmpty())
        return {0, 0, w, h, 1.0};
    auto rect = service.anim_get_rect(kRectProperty, frame, length);
    if (raw.contains('%')) {
        rect.x *= w;
        rect.y *= h;
        rect.w *= w;
        rect.h *= h;
    }
    if (rect.o == DBL_MIN)
        rect.o = 1.0;
    return rect;
}

void TransformSection::reload()
{
    if (m_loading)
        return;
    QScopedValueRollback<bool> guard(m_loading, true);
    const int out = m_producer.get(kFilterOutProperty) ? m_producer.get_int(kFilterOutProperty)
                                                       : m_producer.get_out();
    const int last = qMax(0, out - clipIn());
    const int local = clipFrame();
    {
        QSignalBlocker blocker(m_time);
        m_time->setMaximum(last);
        m_time->setValue(qBound(0, local, last));
    }
    QScopedPointer<Mlt::Filter> filter(findFilter());
    const bool bounded = filter && (filter->get_in() || filter->get_out());
    const int offset = bounded ? filter->get_in() - clipIn() : 0;
    const int length = bounded ? filter->get_out() - filter->get_in() + 1 : last + 1;
    const int frame = qBound(0, local - offset, qMax(0, length - 1));
    const bool outside = local < 0 || local > last || frame != local - offset;
    m_first = qMax(0, offset);
    m_last = qMin(last, offset + length - 1);
    m_inside = !outside;
    const bool simple = filter && (filter->time_to_frames(filter->get(kShotcutAnimInProperty)) > 0
                                || filter->time_to_frames(filter->get(kShotcutAnimOutProperty)) > 0);
    const bool editable = !Settings.playerGPU() && !simple && !outside;
    const double w = MLT.profile().width(), h = MLT.profile().height();
    auto r = filter ? sampleRect(*filter, frame, length) : mlt_rect{0, 0, w, h, 1};
    const double rotation = filter ? filter->anim_get_double(kRotateProperty, frame, length) : 0;
    m_x->setValue(r.x + r.w / 2);
    m_y->setValue(r.y + r.h / 2);
    m_scale->setValue(100 * r.w / w);
    m_rotation->setValue(rotation);
    for (auto box : {m_x, m_y, m_scale, m_rotation}) {
        box->setProperty("loadedValue", box->value());
        box->setEnabled(editable);
    }
    if (!m_opacity->isSliderDown())
        m_opacity->setValue(qRound(100 * r.o));
    m_opacityLabel->setText(QStringLiteral("%1 %").arg(m_opacity->value()));
    m_opacity->setEnabled(editable);
    m_animated = false;
    for (Channel c : {Position, Scale, Rotation, Opacity}) {
        auto &row = m_rows[c];
        const char *name = c == Rotation ? kRotateProperty : kRectProperty;
        Mlt::Animation anim(filter ? filter->get_animation(name) : nullptr);
        row.animated = anim.is_valid() && anim.key_count() > 0;
        row.keyed = row.animated && anim.is_key(frame) && !outside;
        row.curve = row.keyed ? int(anim.keyframe_type(frame)) : -1;
        m_animated |= row.animated;
        int key;
        row.before = row.animated && !anim.previous_key(local - offset - 1, key)
                         ? key + offset : -1;
        row.after = row.animated && !anim.next_key(local - offset + 1, key)
                        ? key + offset : -1;
        row.previous->setEnabled(row.before >= 0 && row.before < local && row.before <= last);
        row.next->setEnabled(row.after > local && row.after <= last && row.after >= 0);
        row.clock->setEnabled(editable);
        row.clock->setChecked(row.animated);
        row.diamond->setEnabled(editable);
        row.diamond->setChecked(row.keyed);
        row.diamond->setText(row.keyed ? "◆" : "◇");
    }
    m_note->setText(Settings.playerGPU() ? tr("Use Effect Controls in GPU mode.")
                    : simple ? tr("Edit Animate In/Out presets in Effect Controls.")
                    : outside ? tr("Seek inside the clip and filter to edit.")
                    : tr("Position, Scale and Opacity share keys. Right-click ◆ for timing and easing."));
}

void TransformSection::moveKey(Channel channel)
{
    const auto &row = m_rows[channel];
    const int frame = clipFrame();
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Move keyframe"));
    auto layout = new QFormLayout(&dialog);
    auto time = new TimeSpinBox;
    time->setRange(qMax(m_first, row.before + 1),
                   row.after < 0 ? m_last : qMin(m_last, row.after - 1));
    time->setValue(frame);
    layout->addRow(tr("Clip time"), time);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted && clipFrame() == frame && time->value() != frame)
        apply(channel, MoveKey, time->value());
}

void TransformSection::apply(Channel channel, Action action, int argument)
{
    if (m_loading || Settings.playerGPU())
        return;
    auto controller = MAIN.filterController();
    auto model = controller->attachedModel();
    const int local = clipFrame();
    if (!model || !model->producer() || model->producer()->get_service() != m_producer.get_service()
        || local < 0 || local > m_time->maximum()) {
        reload();
        return;
    }

    // Capture edits before selecting the filter, which can synchronously reload the panel.
    const double cx = m_x->value(), cy = m_y->value(), scale = m_scale->value() / 100.0;
    const double angle = m_rotation->value(), opacity = m_opacity->value() / 100.0;
    const bool changeX = cx != m_x->property("loadedValue").toDouble();
    const bool changeY = cy != m_y->property("loadedValue").toDouble();
    int row = model->rowForId(kFilterId);
    const bool created = row < 0;
    if (created)
        row = model->addById(kFilterId);
    if (row < 0) {
        reload();
        return;
    }
    controller->setCurrentFilter(row);
    auto filter = controller->currentFilter();
    QScopedPointer<Mlt::Filter> target(findFilter());
    if (!filter || !target || filter->service().get_service() != target->get_service()
        || filter->animateIn() > 0 || filter->animateOut() > 0) {
        reload();
        return;
    }
    const int frame = local + clipIn() - filter->in();
    if (frame < 0 || frame >= filter->duration()) {
        reload();
        return;
    }
    {
        QScopedValueRollback<bool> guard(m_loading, true);
        filter->startUndoParameterCommand(tr("Transform"));
        // A delayed QML loader must never reset an edit or write to another clip.
        if (created) {
            filter->setIsNew(false);
            filter->set("transition.threads", 0);
            filter->set("background", QStringLiteral("color:#00000000"));
            if (!filter->service().get(kRectProperty))
                filter->set(kRectProperty, 0., 0., double(MLT.profile().width()),
                            double(MLT.profile().height()), 1.);
        }
        // Affine defaults to copying the input alpha, ignoring the rectangle mix.
        // Leave existing filters alone until the user explicitly edits opacity.
        if (created || (channel == Opacity && action == Edit))
            filter->set("transition.b_alpha", 0);
        const bool rotate = channel == Rotation;
        const char *name = rotate ? kRotateProperty : kRectProperty;
        auto &service = filter->service();
        // MLT applies percentage units to the whole track. Never mix a new
        // pixel key with percentage keys from an imported preset.
        if (!rotate && (action == Edit || action == ToggleKey))
            filter->removeRectPercents(kRectProperty);
        auto r = sampleRect(service, frame, filter->duration());
        double degrees = service.anim_get_double(kRotateProperty, frame, filter->duration());
        Mlt::Animation anim(service.get_animation(name));
        const bool animated = anim.is_valid() && anim.key_count() > 0;
        const bool keyed = animated && anim.is_key(frame);
        const bool remove = action == ToggleKey && keyed;
        if (action == ChangeCurve || action == MoveKey || (remove && anim.key_count() > 1)) {
            if (keyed) {
                for (int i = 0; i < anim.key_count(); ++i) {
                    if (anim.key_get_frame(i) != frame)
                        continue;
                    if (remove)
                        anim.remove(frame);
                    else if (action == MoveKey)
                        anim.key_set_frame(i, frame + argument - local);
                    else
                        anim.key_set_type(i, mlt_keyframe_type(argument));
                    anim.interpolate();
                    filter->updateUndoCommand(name);
                    emit filter->changed(name);
                    break;
                }
            }
        } else {
            const bool freeze = action == Freeze || remove;
            const int at = !freeze && (animated || action == ToggleKey) ? frame : -1;
            if (action == Edit) {
                if (rotate)
                    degrees = angle;
                else if (channel == Position) {
                    if (changeX)
                        r.x = cx - r.w / 2;
                    if (changeY)
                        r.y = cy - r.h / 2;
                } else if (channel == Scale) {
                    const double width = MLT.profile().width() * scale;
                    const double height = r.w > 0 ? width * r.h / r.w : MLT.profile().height() * scale;
                    r.x += (r.w - width) / 2;
                    r.y += (r.h - height) / 2;
                    r.w = width;
                    r.h = height;
                } else {
                    r.o = opacity;
                }
            }
            if (freeze) {
                // Force a static replacement even if the first key equals the current value.
                Mlt::Properties value;
                if (rotate)
                    value.set(name, degrees);
                else
                    value.set(name, r.x, r.y, r.w, r.h, r.o);
                filter->set(name, QString::fromUtf8(value.get(name)));
            } else if (rotate) {
                filter->set(name, degrees, at);
            } else {
                filter->set(name, r.x, r.y, r.w, r.h, r.o, at);
            }
        }
        filter->endUndoCommand();
    }
    if (action == MoveKey)
        seek(argument);
    reload();
}
