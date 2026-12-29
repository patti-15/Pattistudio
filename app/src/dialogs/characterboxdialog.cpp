/*
 * Copyright (c) 2026 Patti'studio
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

#include "charactercutout.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QScreen>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include <iterator>

// Patti'studio: keep mask controls and preview usable independently of the timeline.
// The picture of a frame; drag to draw the box round the character. The box
// that applies here (drawn on an earlier frame) shows dashed.
class CharacterBoxDialog::Picture : public QWidget
{
public:
    explicit Picture(const QImage &frame, QWidget *parent)
        : QWidget(parent)
        , m_frame(frame)
    {
        QSize size = frame.size();
        // Patti'studio: reserve space for controls on smaller displays.
        const int available = screen()->availableGeometry().height();
        size.scale(860, qBound(180, available - 360, 520), Qt::KeepAspectRatio);
        setFixedSize(size);
        setCursor(Qt::CrossCursor);
    }
    void setFrame(const QImage &frame)
    {
        if (!frame.isNull())
            m_frame = frame;
        update();
    }
    QSize frameSize() const { return m_frame.size(); }
    QRect box;      // drawn on this frame
    QRect earlier;  // drawn on an earlier frame (still followed here)
    std::function<void(const QRect &)> drawn;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(rect(), m_frame);
        if (box.isEmpty() && !earlier.isEmpty()) {
            p.setPen(QPen(QColor(255, 255, 255, 200), 1, Qt::DashLine));
            p.drawRect(toWidget(earlier));
        }
        if (box.isEmpty())
            return;
        const QRect shown = toWidget(box);
        QPainterPath dim;
        dim.addRect(rect());
        dim.addRect(shown);
        p.fillPath(dim, QColor(0, 0, 0, 120));
        p.setPen(QPen(QColor("#20c76a"), 2));
        p.drawRect(shown);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton)
            return;
        m_start = toFrame(e->position().toPoint());
        box = QRect();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton))
            return;
        box = QRect(m_start, toFrame(e->position().toPoint())).normalized() & m_frame.rect();
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && drawn)
            drawn(box);
    }

private:
    double scale() const { return double(width()) / qMax(1, m_frame.width()); }
    QPoint toFrame(const QPoint &p) const { return (QPointF(p) / scale()).toPoint(); }
    QRect toWidget(const QRect &r) const
    {
        return QRectF(QPointF(r.topLeft()) * scale(), QSizeF(r.size()) * scale()).toRect();
    }
    QImage m_frame;
    QPoint m_start;
};

CharacterBoxDialog::CharacterBoxDialog(const QImage &frame, QWidget *parent)
    : CharacterBoxDialog([frame](int) { return frame; }, 1, 30.0, parent)
{}

CharacterBoxDialog::CharacterBoxDialog(std::function<QImage(int)> frameAt,
                                       int frameCount,
                                       double fps,
                                       QWidget *parent)
    : QDialog(parent)
    , m_frameAt(std::move(frameAt))
    , m_frameCount(qMax(1, frameCount))
    , m_fps(fps > 0 ? fps : 30.0)
{
    setWindowTitle(tr("Cut Out Moving Character"));
    auto layout = new QVBoxLayout(this);
    auto hint = new QLabel(
        tr("1. Draw a box round the character, with a little room for weapons and spells.\n"
           "2. Play through with the slider. If the box slides onto someone else in a fight, "
           "go to that frame and draw the box again: the cut-out starts following from there.\n"
           "The result goes on the track above the clip."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    m_picture = new Picture(m_frameAt(0), this);
    m_picture->drawn = [this](const QRect &box) { onBoxDrawn(box); };
    layout->addWidget(m_picture, 0, Qt::AlignHCenter);

    auto row = new QHBoxLayout;
    m_slider = new QSlider(Qt::Horizontal);
    m_slider->setRange(0, m_frameCount - 1);
    m_slider->setSingleStep(1);
    m_slider->setPageStep(qMax(1, qRound(m_fps)));
    m_slider->setTracking(false); // fetch a frame when the handle is let go
    m_slider->setVisible(m_frameCount > 1);
    connect(m_slider, &QSlider::valueChanged, this, &CharacterBoxDialog::showFrame);
    connect(m_slider, &QSlider::sliderMoved, this, [this](int frame) {
        m_position->setText(tr("%1 s").arg(frame / m_fps, 0, 'f', 2));
    });
    // Patti'studio: navigate corrections and optionally guide the whole path by hand.
    m_prevBox = new QPushButton(tr("Prev Box"));
    m_nextBox = new QPushButton(tr("Next Box"));
    connect(m_prevBox, &QPushButton::clicked, this, [this] {
        auto it = m_boxes.lowerBound(m_frame);
        if (it != m_boxes.begin())
            m_slider->setValue((--it).key());
    });
    connect(m_nextBox, &QPushButton::clicked, this, [this] {
        const auto it = m_boxes.upperBound(m_frame);
        if (it != m_boxes.end())
            m_slider->setValue(it.key());
    });
    row->addWidget(m_prevBox);
    row->addWidget(m_slider, 1);
    row->addWidget(m_nextBox);
    m_position = new QLabel;
    m_position->setVisible(m_frameCount > 1);
    row->addWidget(m_position);
    m_clear = new QPushButton(tr("Remove Box Here"));
    m_clear->setToolTip(tr("Remove the box drawn on this frame"));
    m_clear->setVisible(m_frameCount > 1);
    connect(m_clear, &QPushButton::clicked, this, [this] {
        if (m_frame == 0)
            return; // the first frame always needs a box: draw a new one
        m_boxes.remove(m_frame);
        showFrame(m_frame);
    });
    row->addWidget(m_clear);
    m_guided = new QCheckBox(tr("Guided"));
    m_guided->setToolTip(tr("Move between your boxes and hold the last one. Avoids following a different character."));
    connect(m_guided, &QCheckBox::toggled, this, [this] { showFrame(m_frame); });
    row->addWidget(m_guided);
    layout->addLayout(row);

    m_info = new QLabel;
    m_info->setWordWrap(true);
    layout->addWidget(m_info);

    // Patti'studio: margin changes only the final edge, never the tracking mask.
    auto form = new QHBoxLayout;
    m_quality = new QComboBox;
    m_quality->addItem(tr("Fast"), "fast");
    m_quality->addItem(tr("Balanced"), "balanced");
    m_quality->addItem(tr("Fine detail"), "detail");
    m_quality->setCurrentIndex(1);
    m_quality->setToolTip(tr("Fast reuses alternate masks. Fine detail analyzes every frame at higher resolution."));
    m_feather = new QDoubleSpinBox;
    m_feather->setRange(0, 6);
    m_feather->setDecimals(1);
    m_feather->setSingleStep(.2);
    m_feather->setValue(1.2);
    m_feather->setSuffix(tr(" px"));
    m_feather->setToolTip(tr("Use 0 for crisp pixel art or increase for softer edges."));
    m_margin = new QSpinBox;
    m_margin->setRange(-6, 6);
    m_margin->setSuffix(tr(" px"));
    m_margin->setToolTip(tr("Shrink the mask to remove a fringe or expand it to keep thin details."));
    m_aura = new QComboBox;
    m_aura->addItems(CharacterCutout::auras());
    form->addWidget(new QLabel(tr("Quality")));
    form->addWidget(m_quality);
    form->addWidget(new QLabel(tr("Edge")));
    form->addWidget(m_margin);
    form->addWidget(new QLabel(tr("Feather")));
    form->addWidget(m_feather);
    form->addWidget(new QLabel(tr("Aura")));
    form->addWidget(m_aura);
    layout->addLayout(form);
    m_saveToCuts = new QCheckBox(tr("Save to Media > Saved Cuts without adding an overlay"));
    m_saveToCuts->setObjectName("saveToCuts");
    layout->addWidget(m_saveToCuts);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_preview = buttons->addButton(tr("Preview Mask"), QDialogButtonBox::ActionRole);
    m_preview->setToolTip(tr("Draw a box on this frame to test the mask before processing the clip."));
    m_preview->hide();
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Cut Out"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (box().width() < 8 || box().height() < 8) {
            QMessageBox::information(this,
                                     windowTitle(),
                                     tr("Draw a box round the character on the first frame."));
            m_slider->setValue(0);
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    showFrame(0);
}

void CharacterBoxDialog::showFrame(int frame)
{
    m_frame = qBound(0, frame, m_frameCount - 1);
    if (m_frameCount > 1)
        m_picture->setFrame(m_frameAt(m_frame));
    m_picture->box = m_boxes.value(m_frame);
    m_picture->earlier = QRect();
    const auto next = m_boxes.upperBound(m_frame);
    m_nextBox->setEnabled(next != m_boxes.constEnd());
    m_prevBox->setEnabled(m_boxes.lowerBound(m_frame) != m_boxes.constBegin());
    if (next != m_boxes.constBegin() && m_picture->box.isEmpty()) {
        const auto prev = std::prev(next);
        m_picture->earlier = prev.value();
        if (m_guided->isChecked() && next != m_boxes.constEnd()) {
            const double t = double(m_frame - prev.key()) / (next.key() - prev.key());
            auto mix = [t](int a, int b) { return qRound(a + (b - a) * t); };
            m_picture->earlier = QRect(mix(prev->x(), next->x()), mix(prev->y(), next->y()),
                                       mix(prev->width(), next->width()), mix(prev->height(), next->height()));
        }
    }
    m_picture->update();
    m_position->setText(tr("%1 s").arg(m_frame / m_fps, 0, 'f', 2));
    m_clear->setEnabled(m_frame > 0 && m_boxes.contains(m_frame));
    m_preview->setEnabled(m_boxes.contains(m_frame)
                          || (m_guided->isChecked() && !m_picture->earlier.isEmpty()));
    updateInfo();
}

void CharacterBoxDialog::onBoxDrawn(const QRect &box)
{
    if (box.width() < 8 || box.height() < 8)
        m_boxes.remove(m_frame);
    else
        m_boxes.insert(m_frame, box);
    showFrame(m_frame);
}

void CharacterBoxDialog::updateInfo()
{
    const double seconds = m_frameCount / m_fps;
    QString text = tr("Clip: %1 s (%2 frames).").arg(seconds, 0, 'f', 1).arg(m_frameCount);
    if (m_boxes.size() > 1)
        text += ' ' + tr("Boxes on %1 frames.").arg(m_boxes.size());
    if (m_guided->isChecked())
        text += ' ' + tr("Guided follows your boxes and holds the last position.");
    else if (seconds > 15)
        text += ' ' + tr("Tip: shorter clips (under 15 s) are quicker and stay on the character "
                         "more easily. Split the clip first.");
    m_info->setText(text);
}

QRect CharacterBoxDialog::box() const
{
    return m_boxes.value(0);
}

void CharacterBoxDialog::setBox(const QRect &box)
{
    m_boxes.insert(0, box);
    showFrame(m_frame);
}

QString CharacterBoxDialog::boxesArgument() const
{
    QStringList parts;
    for (auto it = m_boxes.constBegin(); it != m_boxes.constEnd(); ++it) {
        const QRect &b = it.value();
        parts << QStringLiteral("%1:%2,%3,%4,%5")
                     .arg(it.key())
                     .arg(b.x())
                     .arg(b.y())
                     .arg(b.width())
                     .arg(b.height());
    }
    return parts.join(';');
}

QString CharacterBoxDialog::aura() const
{
    return m_aura->currentText();
}

// Patti'studio: isolate the bundled Python runtime from Studio's Qt paths.
void CharacterCutout::configureWorker(QProcess *process, const QString &exe)
{
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto key : {"QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QML2_IMPORT_PATH",
                           "QML_IMPORT_PATH", "PYTHONHOME", "PYTHONPATH"})
        env.remove(key);
    env.insert("PYINSTALLER_RESET_ENVIRONMENT", "1");
    process->setProcessEnvironment(env);
    process->setWorkingDirectory(QFileInfo(exe).absolutePath());
    process->setProgram(exe);
}

QStringList CharacterBoxDialog::options() const
{
    return {aura(), m_quality->currentData().toString(),
            QString::number(m_feather->value(), 'f', 1), QString::number(m_margin->value()),
            m_guided->isChecked() ? "guided" : "auto"};
}

bool CharacterBoxDialog::saveToCuts() const
{
    return m_saveToCuts->isChecked();
}

void CharacterBoxDialog::enablePreview(const QString &exe, const QString &source, double start)
{
    m_preview->show();
    connect(m_preview, &QPushButton::clicked, this, [this, exe, source, start] {
        const auto rect = m_boxes.value(m_frame, m_picture->earlier);
        if (rect.isEmpty())
            return;
        QTemporaryDir temp;
        if (!temp.isValid()) {
            QMessageBox::warning(this, windowTitle(), tr("Cannot create a temporary preview folder."));
            return;
        }
        const auto path = temp.filePath("mask.png");
        QDialog sample(this);
        sample.setWindowTitle(tr("Mask Preview"));
        auto layout = new QVBoxLayout(&sample);
        auto label = new QLabel(tr("Separating this frame..."));
        label->setMinimumSize(350, 100);
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, &sample, &QDialog::reject);
        layout->addWidget(buttons);
        QProcess worker;
        CharacterCutout::configureWorker(&worker, exe);
        const auto coords = QStringLiteral("%1,%2,%3,%4").arg(rect.x()).arg(rect.y())
                                .arg(rect.width()).arg(rect.height());
        worker.setArguments(QStringList{"--cut-out-job", source, coords,
            QString::number(start + m_frame / m_fps, 'f', 7), "0", path} + options());
        connect(&worker, &QProcess::finished, &sample, [this, path, rect, label](int, QProcess::ExitStatus) {
            QImage image(path);
            if (image.isNull()) {
                QFile log(path + ".progress");
                const auto line = log.open(QIODevice::ReadOnly)
                    ? QString::fromUtf8(log.readAll()).trimmed().section('\n', -1) : QString();
                label->setText(line.startsWith("error ") ? line.mid(6) : tr("Could not preview the mask."));
                return;
            }
            const auto region = rect.adjusted(-rect.width() / 2, -rect.height() / 3,
                                              rect.width() / 2, rect.height() / 3).intersected(image.rect());
            const QSize size = region.size().scaled(740, m_picture->height(), Qt::KeepAspectRatio);
            QPixmap checker(size);
            QPainter painter(&checker);
            for (int y = 0; y < size.height(); y += 12)
                for (int x = 0; x < size.width(); x += 12)
                    painter.fillRect(x, y, 12, 12, ((x + y) / 12) % 2 ? QColor("#42444a") : QColor("#292b30"));
            painter.setRenderHint(QPainter::SmoothPixmapTransform, region.width() > size.width());
            painter.drawImage(checker.rect(), image, region);
            painter.end();
            label->setPixmap(checker);
        });
        worker.start();
        if (!worker.waitForStarted(5000))
            label->setText(tr("Could not start the preview."));
        sample.exec();
        if (worker.state() != QProcess::NotRunning) {
            worker.kill();
            worker.waitForFinished(3000);
        }
    });
}

namespace CharacterCutout {

QStringList auras()
{
    // Keep in step with AURAS in apps/pattimage/video_cutout.py.
    return {"None",
            "Electric Blue",
            "Empatti Green",
            "Death Knight Purple",
            "Legendary Gold",
            "Fire",
            "Blue Fire",
            "Green Fire",
            "Purple Fire"};
}

} // namespace CharacterCutout
