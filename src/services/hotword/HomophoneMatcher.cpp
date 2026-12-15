#include "HomophoneMatcher.h"

#include <algorithm>

HomophoneMatcher::HomophoneMatcher(const PinyinTable* table)
    : m_table(table ? table : &PinyinTable::builtin())
{
}

HomophoneMatcher::Sound HomophoneMatcher::soundOf(QChar ch) const
{
    Sound s;
    const int sid = m_table->syllableId(ch);
    if (sid < 0) return s;
    s.sids = m_table->alternateIds(ch);
    s.sids.prepend(sid);
    return s;
}

void HomophoneMatcher::setTerms(const QStringList& terms)
{
    m_terms.clear();
    for (const QString& raw : terms) {
        Term term{ raw.trimmed(), {} };
        if (term.text.size() < kMinChars) continue;
        for (const QChar ch : term.text) term.sounds.push_back(soundOf(ch));
        // 含英文、数字、标点的术语不按读音比
        if (std::any_of(term.sounds.cbegin(), term.sounds.cend(), [](const Sound& s) { return s.sids.isEmpty(); })) continue;
        m_terms.push_back(std::move(term));
    }
}

QVector<HomophoneMatcher::Match> HomophoneMatcher::find(const QString& text) const
{
    QVector<Sound> heard;
    heard.reserve(text.size());
    for (const QChar ch : text) heard.push_back(soundOf(ch));

    // 已经写对的术语占住位置，别让另一个同音词去改它
    QVector<bool> taken(text.size(), false);
    for (const Term& term : m_terms)
        for (qsizetype p = text.indexOf(term.text); p >= 0; p = text.indexOf(term.text, p + 1))
            std::fill_n(taken.begin() + p, term.text.size(), true);

    QVector<Match> found;
    for (const Term& term : m_terms) {
        const int n = int(term.sounds.size());
        for (int start = 0; start + n <= text.size(); ++start) {
            bool exact = true;
            int i = 0;
            for (; i < n; ++i) {
                const Sound& a = term.sounds[i];
                const Sound& b = heard[start + i];
                bool same = false, close = false;
                for (const int x : a.sids)
                    for (const int y : b.sids) {
                        same = same || x == y;
                        close = close || m_table->normId(x) == m_table->normId(y);
                    }
                if (!close) break;
                exact = exact && same;
            }
            if (i < n || (!exact && n < kMinFuzzyChars)) continue;
            found.push_back({ start, n, term.text, exact });
        }
    }

    // 重叠时留读音完全相同的，其次字数多的
    std::stable_sort(found.begin(), found.end(), [](const Match& a, const Match& b) {
        if (a.exact != b.exact) return a.exact;
        if (a.length != b.length) return a.length > b.length;
        return a.pos < b.pos;
    });
    QVector<Match> out;
    for (const Match& m : found) {
        if (out.size() >= kMaxMatches) break;
        const auto first = taken.begin() + m.pos;
        if (std::find(first, first + m.length, true) != first + m.length) continue;
        std::fill_n(first, m.length, true);
        out.push_back(m);
    }
    std::sort(out.begin(), out.end(), [](const Match& a, const Match& b) { return a.pos < b.pos; });
    return out;
}
