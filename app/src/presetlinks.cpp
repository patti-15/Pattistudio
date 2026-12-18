// SPDX-License-Identifier: GPL-3.0-or-later
#include "presetlinks.h"

#include <MltFilter.h>
#include <MltService.h>
#include <QRegularExpression>

#include <cmath>
#include <memory>

namespace PresetLinks {

static const char *kOnColour = "#ff24ed93";
static const char *kOffColour = "#ff3a3f47";

int filledBars(const QString &score, int barCount)
{
    static const QRegularExpression re(QStringLiteral("^\\s*(\\d+(?:[.,]\\d+)?)\\s*/\\s*(\\d+)\\s*$"));
    const auto m = re.match(score);
    if (barCount <= 0 || !m.hasMatch())
        return -1;
    const double value = m.captured(1).replace(',', '.').toDouble();
    const int max = m.captured(2).toInt();
    if (max <= 0)
        return -1;
    const int lit = int(std::lround(value / max * barCount));
    return qBound(0, lit, barCount);
}

static bool isText(Mlt::Filter &f)
{
    return f.is_valid() && !qstrcmp(f.get("mlt_service"), "dynamictext");
}

static bool setIfDifferent(Mlt::Filter &f, const char *name, const char *value)
{
    if (!value || !qstrcmp(f.get(name), value))
        return false;
    f.set(name, value);
    return true;
}

bool sync(Mlt::Service &service)
{
    if (!service.is_valid())
        return false;
    bool changed = false;
    const int count = service.filter_count();
    QString score;
    int barCount = 0;
    for (int i = 0; i < count; ++i) {
        std::unique_ptr<Mlt::Filter> f(service.filter(i));
        if (!f || !isText(*f) || f->get_int("pattistudio:plate"))
            continue;
        const char *text = f->get("argument");
        for (int j = i - 1; j >= 0; --j) {
            std::unique_ptr<Mlt::Filter> plate(service.filter(j));
            if (!plate || !isText(*plate) || !plate->get_int("pattistudio:plate"))
                break;
            changed |= setIfDifferent(*plate, "argument", text);
        }
        const char *role = f->get("pattistudio:rating");
        if (!qstrcmp(role, "score"))
            score = QString::fromUtf8(text);
        else if (!qstrcmp(role, "slot"))
            ++barCount;
    }
    const int lit = filledBars(score, barCount);
    if (lit < 0)
        return changed;
    int slot = 0;
    for (int i = 0; i < count; ++i) {
        std::unique_ptr<Mlt::Filter> f(service.filter(i));
        if (!f || !isText(*f) || f->get_int("pattistudio:plate")
            || qstrcmp(f->get("pattistudio:rating"), "slot"))
            continue;
        const char *on = f->get("pattistudio:ratingOn");
        const char *off = f->get("pattistudio:ratingOff");
        changed |= setIfDifferent(*f, "fgcolour", slot < lit ? (on ? on : kOnColour) : (off ? off : kOffColour));
        ++slot;
    }
    return changed;
}

} // namespace PresetLinks
