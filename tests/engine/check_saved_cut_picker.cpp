// SPDX-License-Identifier: GPL-3.0-or-later
// Run with QT_QPA_PLATFORM=offscreen.
#include "dialogs/savedcutpicker.h"
#include <QApplication>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Failed: %s\n", #x); return 1; } } while (false)

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    for (bool race : {false, true}) {
        SavedCutPicker picker(race);
        auto tree = picker.findChild<QTreeWidget *>();
        auto search = picker.findChild<QLineEdit *>();
        auto ok = picker.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        auto queue = picker.findChild<QListWidget *>();
        CHECK(tree && search && ok && !ok->isEnabled());
        CHECK((queue == nullptr) == race);
        QImage thumb(96, 54, QImage::Format_RGB32);
        thumb.fill(Qt::red);
        for (int i = 0; i < 3; ++i) {
            picker.addCut("Arena", "arena.mp4", QString("00:00:0%1").arg(i), "00:00:01", "Video", thumb);
        }
        picker.show();
        app.processEvents();
        auto first = tree->topLevelItem(0);
        auto last = tree->topLevelItem(2);
        CHECK(!first->icon(0).isNull());
        tree->setCurrentItem(last);
        CHECK(ok->isEnabled() && picker.chosen() == QList<int>{2});
        search->setText("00:00:00");
        CHECK(last->isHidden() && !first->isHidden() && !ok->isEnabled());
        search->clear();
        tree->setCurrentItem(last);
        last->setSelected(true);
        if (race) {
            tree->itemDoubleClicked(last, 0);
            CHECK(picker.result() == QDialog::Accepted && picker.chosen() == QList<int>{2});
        } else {
            first->setSelected(true);
            CHECK(picker.chosen() == QList<int>({0, 2}));
            tree->itemDoubleClicked(last, 0);
            search->setText("00:00:00");
            tree->itemDoubleClicked(first, 0);
            tree->itemDoubleClicked(first, 0);
            CHECK(picker.chosen() == QList<int>({2, 0, 0}));
            queue->insertItem(0, queue->takeItem(2));
            CHECK(picker.chosen() == QList<int>({0, 2, 0}));
            queue->setCurrentRow(1);
            for (auto button : picker.findChildren<QPushButton *>())
                if (button->text() == "Remove")
                    button->click();
            CHECK(picker.chosen() == QList<int>({0, 0}));
            CHECK(tree->topLevelItemCount() == 3);
        }
    }
    std::puts("PASS: empty picker, thumbnails, search, multiselect, custom order, repeats, removal, single race selection");
    return 0;
}
