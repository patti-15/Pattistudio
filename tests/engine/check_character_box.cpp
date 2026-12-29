// SPDX-License-Identifier: GPL-3.0-or-later
// Run with QT_QPA_PLATFORM=offscreen. Pass a clip from test_video_cutout.make_video
// and a cut-out worker executable for an optional mask preview integration check.
#include "charactercutout.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QTest>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Failed: %s\n", #x); return 1; } } while (false)

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QImage frame(320, 180, QImage::Format_RGB32);
    frame.fill(Qt::gray);
    CharacterBoxDialog picker([&](int) { return frame; }, 30, 30);
    const auto args = app.arguments();
    picker.enablePreview(args.value(2), args.value(1), 0);
    picker.show();
    app.processEvents();
    auto slider = picker.findChild<QSlider *>();
    auto guided = picker.findChild<QCheckBox *>();
    auto button = [&picker](const QString &name) -> QPushButton * {
        for (auto b : picker.findChildren<QPushButton *>())
            if (b->text() == name)
                return b;
        return nullptr;
    };
    auto preview = button("Preview Mask");
    CHECK(slider && guided && preview && !preview->isEnabled());
    CHECK(picker.options() == QStringList({"None", "balanced", "1.2", "0", "auto"}));
    picker.setBox(QRect(36, 46, 48, 92));
    CHECK(preview->isEnabled());
    slider->setValue(20);
    CHECK(!preview->isEnabled());
    QWidget *picture = nullptr;
    for (auto w : picker.findChildren<QWidget *>())
        if (w->cursor().shape() == Qt::CrossCursor)
            picture = w;
    CHECK(picture);
    const double scale = picture->width() / 320.;
    const QPoint from = (QPointF(156, 46) * scale).toPoint();
    const QPoint to = (QPointF(203, 137) * scale).toPoint();
    QTest::mousePress(picture, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(picture, to);
    QTest::mouseRelease(picture, Qt::LeftButton, Qt::NoModifier, to);
    CHECK(picker.boxesArgument() == "0:36,46,48,92;20:156,46,48,92");
    button("Prev Box")->click();
    CHECK(slider->value() == 0);
    button("Next Box")->click();
    CHECK(slider->value() == 20);
    slider->setValue(10);
    auto saveToCuts = picker.findChild<QCheckBox *>("saveToCuts");
    CHECK(saveToCuts && !picker.saveToCuts());
    saveToCuts->setChecked(true);
    CHECK(picker.saveToCuts());
    guided->setChecked(true);
    CHECK(preview->isEnabled());
    picker.findChild<QDoubleSpinBox *>()->setValue(.6);
    picker.findChild<QSpinBox *>()->setValue(-1);
    CHECK(picker.options() == QStringList({"None", "balanced", "0.6", "-1", "guided"}));
    if (args.size() > 2) {
        bool imageReady = false;
        QTimer poll;
        int elapsed = 0;
        QObject::connect(&poll, &QTimer::timeout, &picker, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto label = dialog->findChild<QLabel *>();
            if (label && !label->pixmap().isNull())
                imageReady = true;
            if (imageReady || ++elapsed >= 120)
                dialog->reject();
        });
        poll.start(100);
        preview->click();
        CHECK(imageReady);
    }
    slider->setValue(20);
    button("Remove Box Here")->click();
    CHECK(picker.boxes().size() == 1);
    std::puts("PASS: box creation, correction navigation, guided controls and removal");
    return 0;
}
