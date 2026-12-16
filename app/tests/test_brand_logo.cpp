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
