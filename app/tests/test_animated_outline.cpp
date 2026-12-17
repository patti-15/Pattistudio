// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: animated outline frames (electric / neon round a logo).
#include "animatedoutline.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QtTest/QtTest>

class TestAnimatedOutline : public QObject
{
    Q_OBJECT

private:
    static QImage ring()
    {
        // A logo-like picture: a filled disc with a hole, on transparency.
        QImage image(400, 400, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::green);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(200, 200), 150, 150);
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.drawEllipse(QPointF(200, 200), 60, 60);
        p.end();
        return image;
    }

private slots:
    void tracesOuterAndHole()
    {
        const auto found = AnimatedOutline::outlines(ring());
        QCOMPARE(found.size(), 2); // the disc and its hole
        // The outer outline lies on the circle of radius 150.
        double worst = 0;
        for (const auto &p : found.first())
            worst = qMax(worst, qAbs(QLineF(p, QPointF(200, 200)).length() - 150));
        QVERIFY2(worst < 4, qPrintable(QString::number(worst)));
        for (const auto &p : found.at(1))
            QVERIFY(qAbs(QLineF(p, QPointF(200, 200)).length() - 60) < 4);
    }

    void opaquePictureGetsItsRectangle()
    {
        QImage image(320, 180, QImage::Format_RGB32);
        image.fill(Qt::red);
        const auto found = AnimatedOutline::outlines(image);
        QCOMPARE(found.size(), 1);
        const QRectF box = found.first().boundingRect();
        QVERIFY(box.width() > 300 && box.height() > 160);
    }

    void logoOnAPlainBackgroundGetsItsShape()
    {
        // Owner report 2026-12-17: a logo saved on a dark, opaque background.
        QImage image(400, 300, QImage::Format_ARGB32);
        image.fill(QColor(18, 18, 20));
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(80, 220, 120));
        p.drawEllipse(QPointF(200, 150), 80, 80);
        p.setBrush(QColor(10, 10, 12)); // a dark hole inside stays part of the logo
        p.drawEllipse(QPointF(200, 150), 20, 20);
        p.end();
        const auto found = AnimatedOutline::outlines(image);
        QVERIFY(!found.isEmpty());
        const QRectF box = found.first().boundingRect();
        QVERIFY2(qAbs(box.width() - 160) < 8 && qAbs(box.height() - 160) < 8,
                 qPrintable(QStringLiteral("%1 x %2").arg(box.width()).arg(box.height())));
        for (const auto &pt : found.first())
            QVERIFY(qAbs(QLineF(pt, QPointF(200, 150)).length() - 80) < 5);
    }

    void fitsLikeAStill()
    {
        const QRectF r = AnimatedOutline::fittedRect(QSize(1000, 1000), QSize(1920, 1080));
        QCOMPARE(r, QRectF(420, 0, 1080, 1080));
    }

    void lottieLoopsAndKeepsTheGlowBelow()
    {
        auto found = AnimatedOutline::outlines(ring());
        for (const auto &preset : AnimatedOutline::presets()) {
            const QString key = preset.first;
            const auto style = AnimatedOutline::styleFor(key);
            QCOMPARE(style.id, key.section(':', 0, 0)); // every preset keeps its own style
            QCOMPARE(style.name, preset.second);
            const QJsonObject doc = AnimatedOutline::lottie(found, QSize(1920, 1080), style);
            const QJsonArray layers = doc["layers"].toArray();
            QVERIFY(layers.size() >= 2); // one per outline at least (the ring has two)
            const int frames = doc["op"].toInt();
            QVERIFY(frames >= 50);
            for (int i = 0; i < layers.size(); ++i) {
                const QJsonObject l = layers.at(i).toObject();
                QCOMPARE(l["ind"].toInt(), i + 1);
                QVERIFY(l["ip"].toInt() >= 0 && l["op"].toInt() <= frames);
                QVERIFY(l["ip"].toInt() < l["op"].toInt());
            }
            // Same input, same file: the project copy is reused.
            QCOMPARE(QJsonDocument(doc).toJson(),
                     QJsonDocument(AnimatedOutline::lottie(found, QSize(1920, 1080), style)).toJson());
        }
    }

    void frameEdgeForVideo()
    {
        QString error;
        const QString path = AnimatedOutline::writeFrameEdge("electric:#4db0ff", QSize(1920, 1080), &error);
        QVERIFY2(!path.isEmpty(), qPrintable(error));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject doc = QJsonDocument::fromJson(f.readAll()).object();
        QCOMPARE(doc["w"].toInt(), 1920);
        QVERIFY(doc["layers"].toArray().size() > 10);
        f.close();
        QFile::remove(path);
    }

    void writesAFile()
    {
        QTemporaryDir dir;
        const QString png = dir.filePath("logo.png");
        QVERIFY(ring().save(png));
        QString error;
        const QString path = AnimatedOutline::write(png, "neon:#40ff1f", QSize(1280, 720), &error);
        QVERIFY2(!path.isEmpty(), qPrintable(error));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(QJsonDocument::fromJson(f.readAll()).isObject());
        f.close();
        QFile::remove(path);
        QVERIFY(AnimatedOutline::write(dir.filePath("missing.png"), "neon", QSize(1280, 720), &error)
                    .isEmpty());
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestAnimatedOutline)
#include "test_animated_outline.moc"
