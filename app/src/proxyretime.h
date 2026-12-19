// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <MltProducer.h>
#include <QByteArray>
#include <QtGlobal>

namespace ProxyRetime {

// Patti'studio: one replacement producer can be reused for many different cuts.
// Keep the unscaled frame count even if the original length was a clock string.
inline void prepare(Mlt::Producer &target)
{
    if (!target.get("_shotcut:resource")) {
        target.set("_shotcut:resource", target.get("resource"));
        target.set("_shotcut:length", target.get_length());
    }
}

inline void apply(Mlt::Producer &target, Mlt::Producer &source)
{
    const QByteArray path(target.get("_shotcut:resource"));
    const int frames = target.get_int("_shotcut:length");
    if (!qstrcmp(source.get("mlt_service"), "timewarp")) {
        const double speed = qAbs(source.get_double("warp_speed"));
        if (speed > 0 && qIsFinite(speed)) {
            // The XML loader already prefixes the resource with the service.
            const QByteArray resource = QByteArray(source.get("warp_speed")) + ':' + path;
            target.set("warp_resource", path.constData());
            target.set("resource", resource.constData());
            target.set("length", qMax(1, qRound(frames / speed)));
            return;
        }
    }
    target.Mlt::Properties::clear("warp_resource");
    target.set("resource", path.constData());
    target.set("length", frames);
}

} // namespace ProxyRetime
