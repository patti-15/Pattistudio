// SPDX-License-Identifier: GPL-3.0-or-later
#include "easingcurve.h"

#include <QtTest/QtTest>

class TestEasingCurve : public QObject
{
    Q_OBJECT

private slots:
    void endsAndShapes()
    {
        const QStringList shapes{"Sinu", "Quad", "Cube", "Quart", "Quint",
                                 "Expo", "Circ", "Back", "Elas", "Boun"};
        for (const auto &shape : shapes) {
            for (const auto &dir : {QStringLiteral("EaseIn"), QStringLiteral("EaseOut"),
                                    QStringLiteral("EaseInOut")}) {
                const QString kind = dir + shape;
                QVERIFY2(qAbs(EasingCurve::value(kind, 0.0)) < 1e-6, qPrintable(kind));
                QVERIFY2(qAbs(EasingCurve::value(kind, 1.0) - 1.0) < 1e-6, qPrintable(kind));
            }
        }
        // Ease in starts slow, ease out starts fast.
        QVERIFY(EasingCurve::value("EaseInCube", 0.5) < 0.2);
        QVERIFY(EasingCurve::value("EaseOutCube", 0.5) > 0.8);
        QCOMPARE(EasingCurve::value("EaseInOutQuad", 0.5), 0.5);
        // Back out overshoots past 1; back in dips below 0.
        QVERIFY(EasingCurve::value("EaseOutBack", 0.7) > 1.0);
        QVERIFY(EasingCurve::value("EaseInBack", 0.2) < 0.0);
        // Elastic out swings around 1; bounce out never passes it.
        bool over = false;
        for (int i = 1; i < 100; ++i) {
            const double t = i / 100.0;
            over = over || EasingCurve::value("EaseOutElas", t) > 1.0;
            QVERIFY(EasingCurve::value("EaseOutBoun", t) <= 1.0 + 1e-9);
        }
        QVERIFY(over);
        QCOMPARE(EasingCurve::value("Hold", 0.99), 0.0);
        QCOMPARE(EasingCurve::value("Linear", 0.3), 0.3);
    }
};

QTEST_GUILESS_MAIN(TestEasingCurve)
#include "test_easing_curve.moc"
