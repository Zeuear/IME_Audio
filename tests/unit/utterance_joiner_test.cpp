#include <gtest/gtest.h>

#include "services/UtteranceJoiner.h"

namespace {
constexpr int kShort = 900;
constexpr int kLong = 3000;
constexpr int kAway = 10000;
}

TEST(UtteranceJoinerTest, FirstUtteranceHasNoPrefixAndHoldsPeriod) {
    UtteranceJoiner j;
    EXPECT_EQ(j.join(QStringLiteral("便如潮水般。"), -1), QStringLiteral("便如潮水般"));
    EXPECT_EQ(j.finish(), QStringLiteral("。"));
}

TEST(UtteranceJoinerTest, ShortPauseJoinsWithComma) {
    UtteranceJoiner j;
    j.join(QStringLiteral("便如潮水般。"), -1);
    EXPECT_EQ(j.join(QStringLiteral("涌入视野。"), kShort), QStringLiteral("，涌入视野"));
}

TEST(UtteranceJoinerTest, LongPauseJoinsWithPeriod) {
    UtteranceJoiner j;
    j.join(QStringLiteral("达到了前所未有的高度。"), -1);
    EXPECT_EQ(j.join(QStringLiteral("只需轻划。"), kLong), QStringLiteral("。只需轻划"));
}

// 隔太久可能已经换了位置输入，不往新位置开头塞标点
TEST(UtteranceJoinerTest, VeryLongPauseAddsNothing) {
    UtteranceJoiner j;
    j.join(QStringLiteral("第一句。"), -1);
    EXPECT_EQ(j.join(QStringLiteral("第二句。"), kAway), QStringLiteral("第二句"));
}

TEST(UtteranceJoinerTest, QuestionAndExclamationStayAndNeedNoPrefix) {
    UtteranceJoiner j;
    EXPECT_EQ(j.join(QStringLiteral("你吃了吗？"), -1), QStringLiteral("你吃了吗？"));
    EXPECT_EQ(j.join(QStringLiteral("吃了。"), kShort), QStringLiteral("吃了"));
    EXPECT_EQ(j.join(QStringLiteral("太好了！"), kShort), QStringLiteral("，太好了！"));
    EXPECT_EQ(j.finish(), QString());
}

// 短语本来就不带句号：后面接话时补标点，结束时不补
TEST(UtteranceJoinerTest, BarePhraseGetsPunctuationOnlyWhenFollowed) {
    UtteranceJoiner j;
    EXPECT_EQ(j.join(QStringLiteral("好的"), -1), QStringLiteral("好的"));
    EXPECT_EQ(j.join(QStringLiteral("我们出发。"), kShort), QStringLiteral("，我们出发"));

    UtteranceJoiner k;
    k.join(QStringLiteral("好的"), -1);
    EXPECT_EQ(k.finish(), QString());
}

TEST(UtteranceJoinerTest, ChineseEndingInLatinWordStillJoinsWithComma) {
    UtteranceJoiner j;
    j.join(QStringLiteral("这里调用API"), -1);
    EXPECT_EQ(j.join(QStringLiteral("然后返回结果。"), kShort), QStringLiteral("，然后返回结果"));
}

TEST(UtteranceJoinerTest, JapaneseUsesIdeographicComma) {
    UtteranceJoiner j;
    j.join(QStringLiteral("今日はいい天気です。"), -1);
    EXPECT_EQ(j.join(QStringLiteral("散歩に行きましょう。"), kShort), QStringLiteral("、散歩に行きましょう"));
}

TEST(UtteranceJoinerTest, WesternUtterancesAreSeparatedBySpace) {
    UtteranceJoiner j;
    EXPECT_EQ(j.join(QStringLiteral("Hello world."), -1), QStringLiteral("Hello world."));
    EXPECT_EQ(j.join(QStringLiteral("Next one."), kShort), QStringLiteral(" Next one."));
    EXPECT_EQ(j.join(QStringLiteral("Far later."), kAway), QStringLiteral("Far later."));
    EXPECT_EQ(j.finish(), QString());
}

TEST(UtteranceJoinerTest, ResetForgetsHeldPeriod) {
    UtteranceJoiner j;
    j.join(QStringLiteral("第一句。"), -1);
    j.reset();
    EXPECT_EQ(j.join(QStringLiteral("第二句。"), kShort), QStringLiteral("第二句"));
}
