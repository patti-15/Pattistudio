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

#include "Logger.h"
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
    m_note = new QLabel(tr("Animated: change it in Effect Controls."));
    m_note->setStyleSheet("color: #9a9aa2;");
    m_note->setWordWrap(true);

    auto title = new QLabel(tr("Transform"));
    title->setStyleSheet("font-weight: bold; padding: 4px 0; border-bottom: 1px solid #3a3a40;");
    auto grid = new QGridLayout;
    grid->setContentsMargins(12, 4, 4, 4);
    grid->setHorizontalSpacing(10);
    grid->addWidget(new QLabel(tr("Position")), 0, 0);
    grid->addWidget(m_x, 0, 1);
    grid->addWidget(m_y, 0, 2);
    grid->addWidget(new QLabel(tr("Scale")), 1, 0);
    grid->addWidget(m_scale, 1, 1);
    grid->addWidget(new QLabel(tr("Rotation")), 2, 0);
    grid->addWidget(m_rotation, 2, 1);
    grid->setColumnStretch(3, 1);

    auto opacityTitle = new QLabel(tr("Opacity"));
    opacityTitle->setStyleSheet("font-weight: bold; padding: 4px 0; border-bottom: 1px solid #3a3a40;");
    auto opacityRow = new QHBoxLayout;
    opacityRow->setContentsMargins(12, 4, 4, 4);
    opacityRow->addWidget(m_opacity, 1);
    opacityRow->addWidget(m_opacityLabel);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 2);
    layout->setSpacing(2);
    layout->addWidget(title);
    layout->addLayout(grid);
    layout->addWidget(m_note);
    layout->addWidget(opacityTitle);
    layout->addLayout(opacityRow);

    for (auto box : {m_x, m_y, m_scale, m_rotation})
        connect(box, &QDoubleSpinBox::editingFinished, this, &TransformSection::apply);
    connect(m_opacity, &QSlider::valueChanged, this, [this](int v) {
        m_opacityLabel->setText(QStringLiteral("%1 %").arg(v));
    });
    connect(m_opacity, &QSlider::sliderReleased, this, &TransformSection::apply);
    connect(m_opacity, &QSlider::actionTriggered, this, [this](int action) {
        if (action != QAbstractSlider::SliderMove)
            QTimer::singleShot(0, this, &TransformSection::apply);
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

void TransformSection::reload()
{
    const double w = MLT.profile().width();
    const double h = MLT.profile().height();
    double x = 0, y = 0, rw = w, rh = h, opacity = 1.0, rotation = 0;
    bool animated = false;
    QScopedPointer<Mlt::Filter> filter(findFilter());
    if (filter) {
        const QString s = QString::fromUtf8(filter->get(kRectProperty));
        animated = s.contains('=');
        mlt_rect r = filter->anim_get_rect(kRectProperty, 0);
        if (s.contains('%')) {
            r.x *= w;
            r.y *= h;
            r.w *= w;
            r.h *= h;
        }
        if (!s.isEmpty()) {
            x = r.x;
            y = r.y;
            rw = r.w;
            rh = r.h;
            opacity = r.o;
        }
        rotation = filter->get_double(kRotateProperty);
        animated = animated || QString::fromUtf8(filter->get(kRotateProperty)).contains('=');
    }
    m_loading = true;
    m_x->setValue(x + rw / 2.0);
    m_y->setValue(y + rh / 2.0);
    m_scale->setValue(w > 0 ? 100.0 * rw / w : 100.0);
    m_rotation->setValue(rotation);
    m_opacity->setValue(qRound(opacity * 100));
    m_opacityLabel->setText(QStringLiteral("%1 %").arg(m_opacity->value()));
    const bool editable = !animated && !Settings.playerGPU();
    for (QWidget *wgt : {static_cast<QWidget *>(m_x), static_cast<QWidget *>(m_y),
                         static_cast<QWidget *>(m_scale), static_cast<QWidget *>(m_rotation),
                         static_cast<QWidget *>(m_opacity)})
        wgt->setEnabled(editable);
    m_note->setVisible(animated);
    m_loading = false;
}

void TransformSection::apply()
{
    if (m_loading)
        return;
    auto controller = MAIN.filterController();
    auto model = controller->attachedModel();
    if (!model || !model->producer() || !model->producer()->is_valid())
        return;
    const bool existed = !QScopedPointer<Mlt::Filter>(findFilter()).isNull();
    // Select the clip's existing filter, or add one. (addById would add a
    // second copy of filters that allow several, and the new copy's panel
    // then reset the value: owner report, Opacity jumped back to 100 %.)
    const int existingRow = existed ? model->rowForId(kFilterId) : -1;
    if (existingRow >= 0)
        MAIN.filterController()->setCurrentFilter(existingRow);
    else
        model->addById(kFilterId);
    const double w = MLT.profile().width();
    const double h = MLT.profile().height();
    const double scale = m_scale->value() / 100.0;
    const double cx = m_x->value();
    const double cy = m_y->value();
    const double rotation = m_rotation->value();
    const double opacity = m_opacity->value() / 100.0;
    auto write = [this, w, h, scale, cx, cy, rotation, opacity]() {
        QmlFilter *filter = MAIN.filterController()->currentFilter();
        if (!filter || QString::fromUtf8(filter->service().get("shotcut:filter")) != kFilterId) {
            LOG_WARNING() << "Transform: Size, Position & Rotate filter is not selected";
            reload();
            return;
        }
        const double rw = w * scale;
        const double rh = h * scale;
        filter->startUndoParameterCommand(tr("Transform"));
        filter->set(kRectProperty, cx - rw / 2.0, cy - rh / 2.0, rw, rh, opacity);
        filter->set(kRotateProperty, rotation);
        filter->endUndoCommand();
        reload();
    };
    // A new filter's own panel sets its defaults when it opens; write after it.
    if (existingRow >= 0)
        write();
    else
        QTimer::singleShot(700, this, write);
}
