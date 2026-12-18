// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: keeps the parts of a text preset in step after an edit.
//
//  - A text's shadow plates (filters marked pattistudio:plate, placed right
//    before the text by scripts/elements/add_plates.py) show the same text.
//  - Rating Bars: the score text ("9/10", marked pattistudio:rating=score)
//    sets how many bar barCount (pattistudio:rating=slot) are lit.
#ifndef PRESETLINKS_H
#define PRESETLINKS_H

#include <QString>

namespace Mlt {
class Service;
}

namespace PresetLinks {

// Lit bars for a score text such as "7/10", "4/5" or "8.5 / 10" shown with
// `barCount` bars. -1 if the text is not a score or there are no barCount.
int filledBars(const QString &score, int barCount);

// Updates plates and rating bars among the filters attached to `service`.
// Returns true if any filter changed.
bool sync(Mlt::Service &service);

} // namespace PresetLinks

#endif
