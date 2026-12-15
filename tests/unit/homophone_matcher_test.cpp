#include <gtest/gtest.h>

#include <QFile>

#include "services/hotword/HomophoneMatcher.h"

static const PinyinTable& table() {
    static const PinyinTable t = []() {
        QFile f(QStringLiteral(IME_AUDIO_RESOURCES_DIR "/data/pinyin_table.txt"));
        EXPECT_TRUE(f.open(QIODevice::ReadOnly));
        return PinyinTable::fromText(QString::fromUtf8(f.readAll()));
    }();
    return t;
}

static QStringList hits(const QStringList& terms, const QString& text) {
    HomophoneMatcher m(&table());
    m.setTerms(terms);
    QStringList out;
    for (const auto& h : m.find(text)) out << text.mid(h.pos, h.length) + ">" + h.term;
    return out;
}

TEST(HomophoneMatcher, SameSoundDifferentTextIsReported) {
    EXPECT_EQ(hits({ "圣灵" }, "靠着胜灵行事"), QStringList{ "胜灵>圣灵" });
}

TEST(HomophoneMatcher, CorrectTextIsLeftAlone) {
    EXPECT_TRUE(hits({ "圣灵", "胜灵" }, "靠着圣灵行事").isEmpty());
}

TEST(HomophoneMatcher, ConfusableSoundsNeedThreeCharacters) {
    // 陵/您 之类只差 n/l、前后鼻音的两字词太容易误报
    EXPECT_TRUE(hits({ "圣灵" }, "生林").isEmpty());
    EXPECT_EQ(hits({ "以弗所" }, "以服说书"), QStringList{ "以服说>以弗所" });
    EXPECT_EQ(hits({ "所罗门" }, "锁罗蒙王"), QStringList{ "锁罗蒙>所罗门" });
}

TEST(HomophoneMatcher, AtMostThreeNonOverlappingSpots) {
    EXPECT_EQ(hits({ "圣灵" }, "胜灵胜灵胜灵胜灵").size(), HomophoneMatcher::kMaxMatches);
}

TEST(HomophoneMatcher, LatinAndSingleCharacterTermsAreIgnored) {
    EXPECT_TRUE(hits({ "神", "GPT模型" }, "深 GPT魔性").isEmpty());
}
