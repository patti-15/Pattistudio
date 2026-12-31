// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: draw in display coordinates and persist only normalized geometry.
#pragma once
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QSlider>
#include <QVBoxLayout>
#include <functional>

class RegionCanvas : public QWidget
{
public:
    QImage frame;
    QRectF region;
    bool ellipse = false;
    bool erase = false;
    std::function<void(bool)> changed;

    QRectF viewportRect() const
    {
        const QSize size = frame.size().scaled(this->size(), Qt::KeepAspectRatio);
        return QRectF((width() - size.width()) / 2., (height() - size.height()) / 2.,
                      size.width(), size.height());
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || !viewportRect().contains(e->position()))
            return;
        dragging = true;
        anchor = normalized(e->position());
        region = {};
        changed(false);
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (dragging) {
            region = QRectF(anchor, normalized(e->position())).normalized();
            changed(region.width() * frame.width() >= 2 && region.height() * frame.height() >= 2);
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton) {
            mouseMoveEvent(e);
            dragging = false;
        }
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor("#101014"));
        const auto view = viewportRect();
        p.drawImage(view, frame);
        if (region.isEmpty())
            return;
        const QRectF box(view.left() + view.width() * region.left(), view.top() + view.height() * region.top(),
                         view.width() * region.width(), view.height() * region.height());
        QPainterPath shape;
        if (ellipse)
            shape.addEllipse(box);
        else
            shape.addRect(box);
        auto shade = shape;
        if (!erase)
            shade.addRect(view);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillPath(shade, QColor(3, 5, 12, 175));
        p.setPen(QPen(erase ? QColor("#ff6277") : QColor("#56efdc"), 2));
        p.drawPath(shape);
    }
private:
    bool dragging = false;
    QPointF anchor;
    QPointF normalized(QPointF pt) const
    {
        auto r = viewportRect();
        return {qBound(0., (pt.x() - r.left()) / r.width(), 1.),
                qBound(0., (pt.y() - r.top()) / r.height(), 1.)};
    }
};

class RegionMaskDialog : public QDialog
{
public:
    RegionCanvas *canvas;
    RegionMaskDialog(int count, std::function<QImage(int)> frameAt, QWidget *parent)
        : QDialog(parent)
    {
        setWindowTitle(tr("Region Mask"));
        auto layout = new QVBoxLayout(this);
        auto row = new QHBoxLayout;
        auto mode = new QComboBox;
        mode->addItems({tr("Copy area to new video clip"), tr("Erase area from clip")});
        auto shape = new QComboBox;
        shape->addItems({tr("Rectangle"), tr("Ellipse")});
        row->addWidget(mode);
        row->addWidget(shape);
        row->addStretch();
        layout->addLayout(row);
        layout->addWidget(new QLabel(tr("Drag to select. Scrub to check the fixed area across the range.")));
        canvas = new RegionCanvas;
        canvas->setCursor(Qt::CrossCursor);
        layout->addWidget(canvas, 1);
        auto scrub = new QSlider(Qt::Horizontal);
        scrub->setRange(0, count - 1);
        scrub->setTracking(false);
        layout->addWidget(scrub);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        auto ok = buttons->button(QDialogButtonBox::Ok);
        ok->setText(tr("Copy Area"));
        ok->setEnabled(false);
        canvas->changed = [ok](bool valid) { ok->setEnabled(valid); };
        connect(mode, &QComboBox::currentIndexChanged, this, [this, ok](int i) {
            canvas->erase = i == 1;
            ok->setText(i ? tr("Erase Area") : tr("Copy Area"));
            canvas->update();
        });
        connect(shape, &QComboBox::currentIndexChanged, this, [this](int i) {
            canvas->ellipse = i == 1;
            canvas->update();
        });
        auto showFrame = [this, frameAt, ok](int i) {
            auto frame = frameAt(i);
            if (frame.isNull()) {
                ok->setEnabled(false);
                canvas->hide();
                return;
            }
            canvas->frame = frame;
            canvas->show();
            ok->setEnabled(canvas->region.width() * frame.width() >= 2
                           && canvas->region.height() * frame.height() >= 2);
            canvas->update();
        };
        connect(scrub, &QSlider::valueChanged, this, showFrame);
        showFrame(0);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        resize(QSize(1024, 720).boundedTo(screen()->availableGeometry().size() * .85));
    }
};
