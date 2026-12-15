#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

#include "PinyinTable.h"

// @brief 术语同音纠错的匹配：找出识别结果里读音像某个术语、写法却不同的片段。纯逻辑，不改文字。
// 两个字的术语只认完全同音，三个字及以上允许 zh/z、n/l、前后鼻音等混淆音。
class HomophoneMatcher
{
public:
    struct Match {
        int pos = 0;
        int length = 0;
        QString term;
        bool exact = false;     // 读音完全相同
    };
    static constexpr int kMinChars = 2;
    static constexpr int kMinFuzzyChars = 3;
    static constexpr int kMaxMatches = 3;   // 再多基本是误报，也选不过来

    explicit HomophoneMatcher(const PinyinTable* table = nullptr);

    void setTerms(const QStringList& terms);
    QVector<Match> find(const QString& text) const;

private:
    struct Sound {
        QVector<int> sids;      // 多音字的全部读音；非汉字为空
    };
    struct Term {
        QString text;
        QVector<Sound> sounds;
    };
    Sound soundOf(QChar ch) const;

    const PinyinTable* m_table;
    QVector<Term> m_terms;
};
