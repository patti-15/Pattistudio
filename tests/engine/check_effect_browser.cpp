// SPDX-License-Identifier: GPL-3.0-or-later
// Run with QT_QPA_PLATFORM=offscreen. Optional output: sample paths for melt.
#include "cinematicmotion.h"
#include "effectsearch.h"
#include "transitionpreview.h"
#include <QGuiApplication>
#include <QPainter>
#include <cstdio>
#include <cstdlib>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Failed: %s\n", #test); return 1; } } while (false)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    CHECK(EffectSearch::normalize("  S\u0130NEMAT\u0130K  ge\u00e7i\u015f ") == "cinematic transition");
    CHECK(EffectSearch::normalize("ye\u015fil ekran") == "green screen");
    CHECK(EffectSearch::matches({"zoom", "punch"}, "Punch Zoom"));
    CHECK(!EffectSearch::matches({"zoom", "punch"}, "Spin Zoom"));
    FILE *output = argc > 1 ? std::fopen(argv[1], "w") : nullptr;
    CHECK(argc == 1 || output);
    for (auto style : {"skyfall", "eclipse", "echopunch", "prismrush", "arcwhip", "focusbloom"}) {
        CHECK(CinematicMotion::supports(style));
        for (bool out : {true, false}) {
            for (int i = 0; i <= 1000; ++i) {
                const auto p = CinematicMotion::pose(style, out, i / 1000.);
                CHECK(50 * (p.zoom - 1) + 1e-8 >= std::max(std::abs(p.x), std::abs(p.y)));
                CHECK(p.sigma >= 0 && p.light >= 0 && p.light < 2);
                if (!i)
                    CHECK(p.zoom == 1 && p.sigma == 0 && p.light == 1 && p.split == 0);
                if (output && i % 125 == 0)
                    std::fprintf(output, "%s %d %d %.8f %.8f %.8f %.8f %.8f %.8f %.8f\n",
                                 style, out, i / 125, p.zoom, p.x, p.y, p.sigma,
                                 p.sigma * CinematicMotion::verticalRatio(style), p.light, p.split);
            }
        }
    }
    if (output)
        std::fclose(output);
    TransitionPreview preview;
    int draws = 0;
    auto draw = [&](double t) {
        ++draws;
        QPixmap card(100, 56);
        card.fill(QColor::fromRgbF(t, 0, 0));
        return card;
    };
    int changes = 0;
    for (int tick = 0; tick < 360; ++tick) {
        auto sample = preview.advance("skyfall", 1, tick, draw);
        if (!sample.isNull()) {
            ++changes;
            double t = qBound(0, tick % 36 - 6, 24) / 24.;
            CHECK(std::abs(sample.toImage().pixelColor(0, 0).redF() - t) < .005);
        }
    }
    CHECK(draws == 25 && changes == 250);
    std::printf("PASS: search, 12012 poses, %d draws and %d card updates in 360 ticks\n", draws, changes);
    preview.advance("skyfall", 2, 7, draw);
    preview.advance("eclipse", 2, 7, draw);
    preview.reset();
    preview.advance("eclipse", 2, 7, draw);
    CHECK(draws == 28);
    return 0;
}
