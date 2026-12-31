// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: render the built-in samples and verify that theme changes preserve content.
#include "dialogs/duellooks.h"
#include "gamingtemplates.h"
#include "statcard.h"
#include <QGuiApplication>
#include <QSet>
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Failed at %d\n", __LINE__); return 1; } } while (false)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const auto presets = DuelLooks::presets();
    QImage gallery(1920, 960, QImage::Format_RGB32);
    gallery.fill(QColor("#11151d"));
    QPainter p(&gallery);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QSet<QString> ids;
    GamingTemplates::HeadToHead h;
    h.a.video = "run.mp4";
    h.a.start = 3.5;
    h.a.end = 63.5;
    h.b.name = "Rival";
    h.layout = "stacked";
    CHECK(GamingTemplates::Style::fromJson({}).look == "classic");
    QImage previous;
    int index = 0;
    for (const auto &s : presets) {
        CHECK(!ids.contains(s.id));
        ids.insert(s.id);
        h.style.look = s.id;
        const auto saved = GamingTemplates::HeadToHead::fromJson(h.toJson());
        CHECK(saved.style.look == s.id && saved.a.video == h.a.video && saved.a.start == 3.5
              && saved.a.end == 63.5 && saved.layout == h.layout && saved.b.name == "Rival");
        auto sample = DuelLooks::sample(s);
        CHECK(!sample.isNull() && sample != previous);
        previous = sample;
        if (s.id == "classic")
            continue;
        auto card = StatCard::Card::defaults();
        card.title = "Seeker";
        card.labelStyle.align = "left";
        card.valueMax = 10;
        card.showValue = true;
        const auto rows = card.toJson().value("rows");
        const auto theme = s.id == "arena" ? QString("circuit") : s.id;
        StatCard::applyTheme(card, theme);
        const auto restored = StatCard::Card::fromJson(card.toJson());
        CHECK(restored.panelEffect == theme && restored.toJson().value("rows") == rows);
        CHECK(restored.title == "Seeker" && restored.valueMax == 10 && restored.showValue);
        const QSize size(1280, 720);
        auto image = StatCard::renderFrame(restored, size, 2.35);
        const auto rect = StatCard::panelRect(restored, size).toAlignedRect();
        CHECK(!image.isNull() && image.pixelColor(rect.center()).alpha() > 0);
        p.save();
        p.translate((index % 2) * 960, (index / 2) * 480);
        QFont font("Segoe UI");
        font.setBold(true);
        font.setPixelSize(28);
        p.setFont(font);
        p.setPen(Qt::white);
        p.drawText(QRect(36, 10, 700, 52), Qt::AlignVCenter, s.title);
        p.drawImage(QRect(36, 78, 552, 310), sample);
        p.drawImage(QRect(608, 63, 326, 340), image, rect);
        DuelArt::ribbon(p, {36, 406, 262, 48}, s.a, false, .5, s.id);
        DuelArt::ribbon(p, {326, 406, 262, 48}, s.b, true, .5, s.id);
        font.setFamily(s.font);
        font.setPixelSize(18);
        p.setFont(font);
        p.setPen(s.a);
        p.drawText(QRect(51, 406, 240, 48), Qt::AlignVCenter, "EMPATTI    01:42.10");
        p.setPen(s.b);
        p.drawText(QRect(330, 406, 242, 48), Qt::AlignRight | Qt::AlignVCenter, "RIVAL    01:49.55");
        p.restore();
        ++index;
    }
    p.end();
    CHECK(index == 4);
    if (argc > 1)
        CHECK(gallery.save(QString::fromLocal8Bit(argv[1])));
    puts("PASS: distinct race looks, legacy fallback, preset round trip, rating content and renders");
}
