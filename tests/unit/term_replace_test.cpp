#include <gtest/gtest.h>
#include "sherpa/HotwordPrompt.h"
#include <QString>
#include <QVector>
#include <QPair>
#include <QTemporaryDir>
#include <QFile>

#include "services/TermsLibraryManager.h"

// ---------- D1 regression tests: ordering & malformed-rule safety ----------
//
// These tests reproduce the class of bug where applyReplaceRules produces
// wrong output because shorter "wrong" keys are matched before longer ones,
// and where malformed rule strings crash or produce empty results instead
// of being safely skipped.

class TermReplaceTest : public ::testing::Test {};

// --- Ordering: longer key wins ---

TEST_F(TermReplaceTest, LongerKeyNotEatenByShorter) {
    // "aa" should become "y", not "xy"
    QString rules = "a=>x;aa=>y";
    QString input = "aa";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "y");
}

TEST_F(TermReplaceTest, LongerKeyBeforeShorterInString) {
    // "甲甲" at end of "乙甲甲" is replaced as a whole, not "甲" twice
    QString rules = "甲=>x;甲甲=>y";
    QString input = "乙甲甲";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "乙y");
}

TEST_F(TermReplaceTest, LongerKeyInMiddleOfString) {
    QString rules = "it=>它;italy=>意大利";
    QString input = "italy is it";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "意大利 is 它");
}

TEST_F(TermReplaceTest, OverlappingKeysPrefersLongest) {
    // Among "ab", "abc", "bc" — "abc" is longest, should win at position 0-2
    QString rules = "ab=>X;abc=>Y;bc=>Z";
    QString input = "abc";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "Y");
}

TEST_F(TermReplaceTest, MultipleShortKeysDoNotCorruptLonger) {
    QString rules = "a=>1;b=>2;ab=>long";
    QString input = "ab a b";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "long 1 2");
}

// --- Malformed rules: should be silently skipped, not crash ---

TEST_F(TermReplaceTest, EmptyWrongWordSkipped) {
    // "=>x" has empty wrong word → rule is malformed, should be skipped
    QString rules = "=>skip;x=>yes";
    QString input = "x";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "yes");
}

TEST_F(TermReplaceTest, EmptyCorrectValueIsDeletion) {
    // "a=>" has empty correct value → treats as deletion (intentional behavior)
    QString rules = "呃=>";
    QString input = "那呃个呃";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "那个");
}

TEST_F(TermReplaceTest, RuleWithoutArrowSkipped) {
    // "invalid" has no => → should be skipped
    QString rules = "invalid;a=>b";
    QString input = "a";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "b");
}

// --- Edge cases ---

TEST_F(TermReplaceTest, EmptyRulesReturnsOriginal) {
    QString result = TermsLibraryManager::applyReplaceRules("hello world", "");
    EXPECT_EQ(result, "hello world");
}

TEST_F(TermReplaceTest, NoMatchReturnsOriginal) {
    QString rules = "foo=>bar";
    QString result = TermsLibraryManager::applyReplaceRules("hello", rules);
    EXPECT_EQ(result, "hello");
}

TEST_F(TermReplaceTest, ExactMatchAtBoundaries) {
    QString rules = "ok=>OK";
    QString input = "ok";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "OK");
}

TEST_F(TermReplaceTest, MultipleOccurrencesSameRule) {
    QString rules = "hi=>hello";
    QString input = "hi there hi";
    QString result = TermsLibraryManager::applyReplaceRules(input, rules);
    EXPECT_EQ(result, "hello there hello");
}

TEST_F(TermReplaceTest, RulesAlreadySortedByLength) {
    // Rules provided longest-first should behave identically
    QString rulesA = "甲甲=>y;甲=>x";
    QString rulesB = "甲=>x;甲甲=>y";
    QString input = "乙甲甲";
    QString resultA = TermsLibraryManager::applyReplaceRules(input, rulesA);
    QString resultB = TermsLibraryManager::applyReplaceRules(input, rulesB);
    EXPECT_EQ(resultA, resultB);
    EXPECT_EQ(resultA, "乙y");
}

TEST_F(TermReplaceTest, LatinWordsOnlyMatchWholeWords) {
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("wait for ai and aid", "ai=>AI"), "wait for AI and aid");
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("用ai写", "ai=>AI"), "用AI写");
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("25g 和 5g", "5g=>5G"), "25g 和 5G");
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("用gpt4写", "gpt=>GPT"), "用GPT4写");
}

TEST_F(TermReplaceTest, HugeRuleListStillRestoresEveryPlaceholder) {
    QString rules;
    for (int i = 0; i < 70000; ++i) rules += QString("甲%1乙=>x;").arg(i);
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("开八斯", rules + "开=>a;八=>b;斯=>c"), "abc");
}

TEST_F(TermReplaceTest, DigitRuleDoesNotTouchPlaceholders) {
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("苹果 1", "苹果=>apple;1=>one"), "apple one");
}

// ---------- 词条规则生成 ----------
// 词库指向临时文件，不碰用户的 terms.tsv

namespace {
TermItem term(const QString& heard, const QString& correct, bool enabled = true) {
    TermItem t;
    t.setHeard(TermsLibraryManager::splitWords(heard));
    t.correct = correct;
    t.enabled = enabled;
    return t;
}
} // namespace

class TermRulesTest : public ::testing::Test {
protected:
    void SetUp() override { mgr.items().clear(); }
    QTemporaryDir dir;
    TermsLibraryManager mgr{ dir.filePath("terms.tsv") };
};

TEST_F(TermRulesTest, HeardRoundTripsThroughWrongAndAliases) {
    const TermItem t = term("开八斯，k8s、K8S", "Kubernetes");
    EXPECT_EQ(t.wrong, "开八斯");
    EXPECT_EQ(t.heard(), (QStringList{"开八斯", "k8s", "K8S"}));
}

TEST_F(TermRulesTest, HotwordsContainOnlyCorrectSpelling) {
    mgr.items() << term("开八斯, k8s", "Kubernetes");
    const auto rules = mgr.buildAllRules();
    EXPECT_EQ(rules.hotwords, (QStringList{"Kubernetes"}));
}

TEST_F(TermRulesTest, EveryHeardWordBecomesReplaceRule) {
    mgr.items() << term("开八斯, k8s", "Kubernetes");
    const auto rules = mgr.buildAllRules();
    EXPECT_EQ(TermsLibraryManager::applyReplaceRules("用开八斯和k8s", rules.replaceRules), "用Kubernetes和Kubernetes");
}

TEST_F(TermRulesTest, CorrectOnlyTermIsHotwordAndVocabButNotReplace) {
    mgr.items() << term("", "李韬");
    const auto rules = mgr.buildAllRules();
    EXPECT_TRUE(rules.replaceRules.isEmpty());
    EXPECT_EQ(rules.hotwords, (QStringList{"李韬"}));
    EXPECT_EQ(rules.aiVocab, "李韬");
}

TEST_F(TermRulesTest, LegacyModeIsIgnored) {
    TermItem t = term("克劳德", "Claude");
    t.mode = "hotword";
    mgr.items() << t;
    const auto rules = mgr.buildAllRules();
    EXPECT_EQ(rules.replaceRules, "克劳德=>Claude");
}

TEST_F(TermRulesTest, DisabledTermProducesNothing) {
    mgr.items() << term("克劳德", "Claude", false);
    const auto rules = mgr.buildAllRules();
    EXPECT_TRUE(rules.replaceRules.isEmpty());
    EXPECT_TRUE(rules.hotwords.isEmpty());
}

TEST_F(TermRulesTest, CorrectOnlyTermsDoNotConflictWithEachOther) {
    mgr.items() << term("", "李韬") << term("", "ImeAudio");
    EXPECT_TRUE(mgr.checkConflicts().isEmpty());
}

TEST_F(TermRulesTest, ConflictsAreFoundAcrossAliases) {
    mgr.items() << term("开八斯, k8s", "Kubernetes") << term("k8s", "K8s");
    EXPECT_EQ(mgr.checkConflicts().size(), 1);
    EXPECT_EQ(mgr.duplicateHeard({"K8S"}, 1), "K8S");
    EXPECT_TRUE(mgr.duplicateHeard({"新词"}).isEmpty());
}

// 加载会把内容规整后存回同一个文件
TEST_F(TermRulesTest, LoadingCanSaveBackToTheSameFile) {
    const QString path = dir.filePath("same.tsv");
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write("1\tfoo\tbar\n");
    f.close();
    TermsLibraryManager lib(path);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly | QIODevice::Text));
    EXPECT_EQ(f.readAll(), "1\tfoo\tbar\t\tall\t\t\n");
}

TEST_F(TermRulesTest, ImportReadsOnlyDictionaryRowsAndLeavesTheLibraryAlone) {
    mgr.items() << term("克劳德", "Claude");
    const QString path = dir.filePath("import.tsv");
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(QString("name\tprice\tnote\n1\t开八斯\tKubernetes\n").toUtf8());
    f.close();

    QVector<TermItem> items;
    ASSERT_TRUE(TermsLibraryManager::readImportFile(path, &items));
    ASSERT_EQ(items.size(), 1);
    EXPECT_EQ(items[0].correct, "Kubernetes");
    EXPECT_EQ(mgr.items().size(), 1);

    EXPECT_EQ(mgr.mergeItems(items), 1);
    EXPECT_EQ(mgr.mergeItems(items), 0);   // 已有的条目不重复追加
    EXPECT_EQ(mgr.items().size(), 2);
}

TEST(HotwordPrompt, JoinsWithAsciiCommaDedupesAndKeepsOrder) {
    EXPECT_EQ(HotwordPrompt::build("Kubernetes\n李韬\nKubernetes\n"), "Kubernetes,李韬");
    EXPECT_EQ(HotwordPrompt::build(""), "");
}

TEST(HotwordPrompt, CommaInsideAWordIsNotSplitIntoTwoWords) {
    EXPECT_EQ(HotwordPrompt::build("a,b\nc，d"), "a b,c d");
}

TEST(HotwordPrompt, CapsWordCountAndLengthKeepingTheEarlierWords) {
    QString many;
    for (int i = 0; i < 100; ++i) many += QString("w%1\n").arg(i);
    const QString csv = HotwordPrompt::build(many);
    EXPECT_EQ(HotwordPrompt::count(csv), HotwordPrompt::kMaxWords);
    EXPECT_TRUE(csv.startsWith("w0,w1,"));
    EXPECT_LE(HotwordPrompt::count(HotwordPrompt::build("一二三四五六\n七八九十一二", 10, 8)), 1);   // 字数上限
}
