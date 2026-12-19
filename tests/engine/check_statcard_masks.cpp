// SPDX-License-Identifier: GPL-3.0-or-later
// Build with app/src/statcard.cpp and Qt6 Core + Gui. No editor or display needed.
#include "statcard.h"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <iostream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    const QString path = temp.filePath("mask.png");
    for (const auto &kind : StatCard::kinds()) {
        const auto original = StatCard::Card::defaultsFor(kind.first);
        for (const QSize size : {QSize(1920, 1080), QSize(1080, 1920)}) {
            auto same = original;
            same.panelFill = !same.panelFill;
            if (!StatCard::samePanelMask(original, same, size))
                return 2;
            auto resized = original;
            resized.panelWidth *= 0.75;
            auto rounded = original;
            rounded.radius += 8;
            auto moved = original;
            moved.position = original.position == "right" ? "left" : "right";
            const QImage reference = StatCard::renderMask(original, size);
            for (const auto &card : {resized, rounded, moved}) {
                const bool samePixels = reference == StatCard::renderMask(card, size);
                if (StatCard::samePanelMask(original, card, size) != samePixels)
                    return 3;
            }
            if (!StatCard::saveMask(original, size, path)
                || StatCard::saveMask(original, QSize(), path)
                || StatCard::saveMask(original, size, temp.filePath("missing/mask.png"))
                || QImage(path).convertToFormat(reference.format()) != reference)
                return 4;
        }
        std::cout << "PASS " << kind.first.toStdString() << " landscape and portrait\n";
    }
}
