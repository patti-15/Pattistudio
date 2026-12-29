// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: accept short editing terms in either language and in any order.
#pragma once

#include <QHash>
#include <QStringList>
#include <algorithm>

namespace EffectSearch {
inline QString normalize(const QString &input)
{
    static const QHash<QString, QString> aliases{
        {"ge\u00e7i\u015f", "transition"}, {"gecis", "transition"},
        {"ge\u00e7i\u015fler", "transition"}, {"gecisler", "transition"},
        {"sinematik", "cinematic"}, {"bulan\u0131kl\u0131k", "blur"},
        {"bulaniklik", "blur"}, {"bulan\u0131kla\u015ft\u0131r", "blur"},
        {"titreme", "shake"}, {"sars\u0131nt\u0131", "shake"}, {"sarsinti", "shake"},
        {"yak\u0131nla\u015ft\u0131r", "zoom"}, {"yakinlastir", "zoom"},
        {"parlama", "glow"}, {"ate\u015f", "fire"}, {"ates", "fire"},
        {"duman", "smoke"}, {"patlama", "explosion"}, {"kar", "snow"},
        {"ye\u015fil", "green"}, {"yesil", "green"}, {"ekran", "screen"},
        {"skor", "scoreboard"}, {"favoriler", "favorites"}};
    auto words = input.simplified().toLower().remove(QChar(0x0307)).split(' ', Qt::SkipEmptyParts);
    for (auto &word : words)
        word = aliases.value(word, word);
    return words.join(' ');
}

inline bool matches(const QStringList &words, const QString &haystack)
{
    return std::all_of(words.cbegin(), words.cend(), [&](const QString &word) {
        return haystack.contains(word, Qt::CaseInsensitive);
    });
}
} // namespace EffectSearch
