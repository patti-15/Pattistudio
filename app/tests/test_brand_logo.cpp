// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: the owner's logo for logo animations (shared with Pattimage).
#include "brandlogo.h"

#include <QPainter>
#include <QtTest/QtTest>

class TestBrandLogo : public QObject
{
    Q_OBJECT

private slots:
    void keysADarkBackground()
    {
        QImage logo(200, 100, QImage::Format_RGB32);
        logo.fill(QColor(10, 10, 14));
        QPainter p(&logo);
        p.fillRect(60, 30, 80, 40, QColor(40, 230, 120));
        p.end();
        const QImage keyed = BrandLogo::keyed(logo);
        QCOMPARE(qAlpha(keyed.pixel(5, 5)), 0);       // background gone
        QCOMPARE(qAlpha(keyed.pixel(100, 50)), 255);  // logo kept
        QVERIFY(qGreen(keyed.pixel(100, 50)) > 200);
    }

    void keepsDarkPartsInsideTheLogo()
    {
        QImage logo(200, 200, QImage::Format_RGB32);
        logo.fill(QColor(12, 12, 16));
        QPainter p(&logo);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(240, 200, 40));
        p.drawRect(40, 40, 120, 120);  // a gold badge
        p.setBrush(QColor(12, 12, 16)); // with a dark letter inside
        p.drawRect(80, 80, 40, 40);
        p.end();
        const QImage keyed = BrandLogo::keyed(logo);
        QCOMPARE(qAlpha(keyed.pixel(3, 3)), 0);
        QCOMPARE(qAlpha(keyed.pixel(100, 100)), 255); // dark inside stays
        QCOMPARE(qAlpha(keyed.pixel(50, 50)), 255);
        QCOMPARE(qRed(keyed.pixel(50, 50)), 240);     // colours unchanged
    }

    void keysAWhiteBackground()
    {
        QImage logo(120, 80, QImage::Format_RGB32);
        logo.fill(Qt::white);
        QPainter p(&logo);
        p.fillRect(30, 20, 60, 40, QColor(200, 30, 30));
        p.end();
        const QImage keyed = BrandLogo::keyed(logo);
        QCOMPARE(qAlpha(keyed.pixel(2, 2)), 0);
        QCOMPARE(qAlpha(keyed.pixel(60, 40)), 255);
    }

    void leavesTransparentAndLightLogosAlone()
    {
        QImage clear(50, 50, QImage::Format_ARGB32);
        clear.fill(Qt::transparent);
        QCOMPARE(BrandLogo::keyed(clear), clear);
        QImage light(50, 50, QImage::Format_RGB32);
        light.fill(Qt::white);
        QCOMPARE(qAlpha(BrandLogo::keyed(light).pixel(2, 2)), 255);
    }

    void remembersTheLogo()
    {
        QTemporaryDir home;
        qputenv("LOCALAPPDATA", home.path().toUtf8());
        QCOMPARE(BrandLogo::path(), QString());
        const QString file = home.filePath("logo.png");
        QImage(10, 10, QImage::Format_RGB32).save(file);
        BrandLogo::setPath(file);
        QCOMPARE(QDir::fromNativeSeparators(BrandLogo::path()), file);
        QVERIFY(!BrandLogo::preparedFile(file).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestBrandLogo)
#include "test_brand_logo.moc"
