#include "TextPostProcessor.h"
#include "TermsLibraryManager.h"
#include <QRegularExpression>

TextPostProcessor::TextPostProcessor(QObject *parent) : QObject(parent) {}

void TextPostProcessor::setReplaceRules(const QString& rules) {
    m_replaceRules = rules;
}

void TextPostProcessor::setLanguage(const QString& lang) {
    m_language = lang;
}

QString TextPostProcessor::postProcess(const QString& rawText) {
    QString text = rawText;
    text = TermsLibraryManager::applyReplaceRules(text, m_replaceRules);
    const bool dictatedChinese = m_autoPunctuation && m_language == QStringLiteral("zh");
    if (dictatedChinese) text = removeChineseFillers(text);
    if (m_autoPunctuation) {
        text = addAutoPunctuation(text, m_language);
    }
    return text.trimmed();
}

QString TextPostProcessor::removeChineseFillers(const QString& text) {
    static const QRegularExpression kFiller(QStringLiteral("[嗯呃]+[，、,]?"));
    static const QRegularExpression kStandaloneAh(QStringLiteral("(?<![\\p{L}\\p{N}])啊+(?:[，、,。]|$)"));
    static const QRegularExpression kRepeatedComma(QStringLiteral("([，、])[，、]+"));
    static const QRegularExpression kCommaBeforeStop(QStringLiteral("[，、]+([。！？])"));
    static const QRegularExpression kLeadingPunct(QStringLiteral("^[\\s，、,。]+"));

    QString out = text;
    out.remove(kFiller);
    out.remove(kStandaloneAh);
    out.replace(kRepeatedComma, QStringLiteral("\\1"));
    out.replace(kCommaBeforeStop, QStringLiteral("\\1"));
    out.remove(kLeadingPunct);
    return out;
}

QString TextPostProcessor::addAutoPunctuation(const QString& text, const QString& language) {
    if (text.isEmpty()) {
        return QString();
    }

    QString finalText = text.trimmed();
    if (finalText.isEmpty() || endsWithSentencePunctuation(text)) {
        return text;
    }

    QString suffix = pickSuffix(text, language);
    finalText.append(suffix);
    return finalText;
}

bool TextPostProcessor::endsWithSentencePunctuation(const QString& text) const {
    QString cleanText = text.trimmed();
    static const QString kClosers = QStringLiteral("\"')]}”’」』）】》");
    while (!cleanText.isEmpty() && kClosers.contains(cleanText.back())) {
        cleanText.chop(1);
    }
    if (cleanText.isEmpty()) {
        return false;
    }

    QChar lastChar = cleanText.at(cleanText.length() - 1);
    if (lastChar == '.' || lastChar == '!' || lastChar == '?' ||
        lastChar == ',' || lastChar == ';' || lastChar == ':') {
        return true;
    }

    if (cleanText.endsWith(QStringLiteral("。")) ||
        cleanText.endsWith(QStringLiteral("！")) ||
        cleanText.endsWith(QStringLiteral("？")) ||
        cleanText.endsWith(QStringLiteral("，")) ||
        cleanText.endsWith(QStringLiteral("；")) ||
        cleanText.endsWith(QStringLiteral("："))) {
        return true;
    }
    return false;
}

QString TextPostProcessor::pickSuffix(const QString& text, const QString& language) const {
    if (text.isEmpty()) {
        return QStringLiteral(".");
    }

    QString cleanText = text.trimmed();
    if (cleanText.isEmpty()) {
        return QStringLiteral(".");
    }

    // 按识别语言而非字节猜：西语/法语等带重音字符也是非 ASCII，曾误落进中文分支吐出「。」
    // 中日用全角标点，其余语言用 ASCII 标点
    const bool useFullwidthPunctuation = (language == QStringLiteral("zh") || language == QStringLiteral("ja"));

    if (!useFullwidthPunctuation) {
        if (cleanText.endsWith(QStringLiteral("?"))) return QStringLiteral("?");
        if (cleanText.endsWith(QStringLiteral("!"))) return QStringLiteral("!");
        if (cleanText.endsWith(QStringLiteral("."))) return QStringLiteral(".");

        // 疑问词只看句首；"Do it now" 是祈使句，所以 do / have 单列
        static const QRegularExpression kQuestion(QStringLiteral(
            "^(?:(?:what|how|why|where|when|who|which) "
            "(?:is|are|was|were|do|does|did|can|could|would|will|should|have|has|time|about|many|much|long|old|far|not)\\b"
            "|(?:is|are|was|were|am|can|could|would|will|should|does|did|has) "
            "(?:i|you|he|she|it|we|they|this|that|there)\\b"
            "|(?:do|have) (?:i|you|we|they)\\b)"),
            QRegularExpression::CaseInsensitiveOption);
        if (kQuestion.match(cleanText).hasMatch()) return QStringLiteral("?");

        static const QRegularExpression kExclaim(
            QStringLiteral("\\b(?:too good|awesome|terrific|so great|so nice)$"),
            QRegularExpression::CaseInsensitiveOption);
        if (kExclaim.match(cleanText).hasMatch()) return QStringLiteral("!");

        return QStringLiteral(".");
    }

    static const QString cnQuestionSuffixes = QStringLiteral("吗么嘛呢");
    if (cnQuestionSuffixes.contains(cleanText.back())) {
        return QStringLiteral("？");
    }

    // Chinese/CJK question keywords:
    // 什么 怎么 为什么 是否 能不能 可不 要不要 有没有 哪 谁 行不
    static const QStringList cnQuestionKeywords = {
        QStringLiteral("什么"), QStringLiteral("怎么"), QStringLiteral("为什么"),
        QStringLiteral("是否"), QStringLiteral("是不是"),
        QStringLiteral("能不能"), QStringLiteral("可不"),
        QStringLiteral("要不要"), QStringLiteral("有没有"),
        QStringLiteral("行不"), QStringLiteral("哪儿"),
        QStringLiteral("哪里"), QStringLiteral("谁"),
        QStringLiteral("多少"), QStringLiteral("几点"),
        QStringLiteral("几号")
    };
    for (const QString& kw : cnQuestionKeywords) {
        if (cleanText.contains(kw)) {
            return QStringLiteral("？");
        }
    }

    static const QString cnExclaimSuffixes = QStringLiteral("啊呀哇啦");
    if (cnExclaimSuffixes.contains(cleanText.back())) {
        return QStringLiteral("！");
    }

    // Chinese/CJK exclamation keywords: 太好了 太棒了 真棒 好厉害 牛啊
    static const QStringList cnExclaimKeywords = {
        QStringLiteral("太好"), QStringLiteral("太棒"),
        QStringLiteral("真棒"), QStringLiteral("好厉害"),
        QStringLiteral("牛啊")
    };
    for (const QString& kw : cnExclaimKeywords) {
        if (cleanText.contains(kw)) {
            return QStringLiteral("！");
        }
    }

    return QStringLiteral("。");
}
