#include "UtteranceJoiner.h"

// 按码位区间判断：PCRE2 的 \p{Hiragana} 按 Script_Extensions 匹配，会把「。」也算成假名
namespace {
bool isKana(char16_t c) {
    return (c >= 0x3040 && c <= 0x30FF) || (c >= 0xFF66 && c <= 0xFF9F);
}

bool isHan(char16_t c) {
    return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0xF900 && c <= 0xFAFF);
}

bool hasCjk(const QString& text) {
    for (QChar c : text)
        if (isHan(c.unicode()) || isKana(c.unicode())) return true;
    return false;
}

bool hasKana(const QString& text) {
    for (QChar c : text)
        if (isKana(c.unicode())) return true;
    return false;
}
}

QString UtteranceJoiner::join(const QString& text, int gapMs) {
    if (text.isEmpty()) return text;

    QString prefix;
    if (gapMs >= 0 && gapMs <= kFreshStartGapMs) {
        switch (m_tail) {
        case Tail::Period:
        case Tail::Bare:
            if (gapMs < kCommaMaxGapMs) prefix = m_japanese ? QStringLiteral("、") : QStringLiteral("，");
            else prefix = QStringLiteral("。");
            break;
        case Tail::Western:
            if (!text.front().isSpace()) prefix = QStringLiteral(" ");
            break;
        case Tail::None:
            break;
        }
    }

    QString body = text;
    if (hasCjk(body)) {
        m_japanese = hasKana(body);
        if (body.endsWith(QChar(0x3002))) {
            body.chop(1);
            m_tail = Tail::Period;
        }
        else {
            m_tail = body.back().isLetterOrNumber() ? Tail::Bare : Tail::None;
        }
    }
    else {
        m_tail = body.back().isSpace() ? Tail::None : Tail::Western;
    }
    return prefix + body;
}

QString UtteranceJoiner::finish() {
    const bool period = m_tail == Tail::Period;
    m_tail = Tail::None;
    return period ? QStringLiteral("。") : QString();
}
