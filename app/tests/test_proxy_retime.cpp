// SPDX-License-Identifier: GPL-3.0-or-later
#include "proxyretime.h"

#include <MltProfile.h>
#include <QtTest/QtTest>

class TestProxyRetime : public QObject
{
    Q_OBJECT

private slots:
    void successiveCutsUseOriginalLength()
    {
        Mlt::Profile profile;
        profile.set_frame_rate(30, 1);
        Mlt::Producer target(mlt_producer_new(nullptr));
        target.set_profile(profile);
        target.set("length", "00:00:06.000");
        const QByteArray path("C:/media/test proxy.mp4");
        target.set("resource", path.constData());

        for (const int rate : {3, 5, 6, 1, 5, 3, 1, -5, 1}) {
            Mlt::Producer source(mlt_producer_new(nullptr));
            source.set("mlt_service", rate == 1 ? "avformat" : "timewarp");
            source.set("warp_speed", rate);
            ProxyRetime::prepare(target);
            ProxyRetime::apply(target, source);
            const int length = 180 / qAbs(rate);
            target.set_in_and_out(length / 2, length - 1);
            QCOMPARE(target.get_length(), length);
            QCOMPARE(target.get_in(), length / 2);
            QCOMPARE(target.get_out(), length - 1);
            const auto expected = rate == 1 ? path : QByteArray::number(rate) + ':' + path;
            QCOMPARE(QByteArray(target.get("resource")), expected);
            QCOMPARE(QByteArray(target.get("warp_resource")), rate == 1 ? QByteArray() : path);
        }
    }
};

QTEST_GUILESS_MAIN(TestProxyRetime)
#include "test_proxy_retime.moc"
