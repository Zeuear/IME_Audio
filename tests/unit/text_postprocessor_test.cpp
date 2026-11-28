#include <gtest/gtest.h>
#include <QString>

// RED PHASE: This test will not compile until TextPostProcessor is extracted
// from TranscriptionService::postProcess into a testable public interface.
#include "services/TextPostProcessor.h"

class TextPostProcessorTest : public ::testing::Test {};

// --- Punctuation auto-append for Sherpa backend ---
TEST_F(TextPostProcessorTest, AppendsPeriodForIncompleteEnglishSentence) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("Hello world", "en");
    EXPECT_EQ(result, "Hello world.");
}

TEST_F(TextPostProcessorTest, AppendsQuestionMarkForIncompletedQuestion) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("What time is it", "en");
    EXPECT_EQ(result, "What time is it?");
}

TEST_F(TextPostProcessorTest, AppendsChineseFullStopForIncompleteChinese) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("今天天气很好", "zh");
    EXPECT_EQ(result, "今天天气很好。");
}

TEST_F(TextPostProcessorTest, DoesNotAppendWhenAlreadyEndsWithPunctuation) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("Hello world.", "en");
    EXPECT_EQ(result, "Hello world.");
}

TEST_F(TextPostProcessorTest, DoesNotAppendWhenAlreadyEndsWithChinesePunctuation) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("你好吗？", "zh");
    EXPECT_EQ(result, "你好吗？");
}

TEST_F(TextPostProcessorTest, DetectsAskingQuestionByAskingWords) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("What is the plan", "en");
    EXPECT_EQ(result, "What is the plan?");
}

TEST_F(TextPostProcessorTest, DetectsAskingQuestionByAskingWordsChinese) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("今天几点", "zh");
    EXPECT_EQ(result, "今天几点？");
}

// 回归：西语等带重音符号的拉丁文字之前被 ">127 字节" 的粗糙判断误当成中文，
// 补的是中文全角句号「。」而不是西式句点，这里锁死按 language 分支而不是猜字节
TEST_F(TextPostProcessorTest, AppendsAsciiPeriodForIncompleteSpanishSentence) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("Hola qué tal estás", "es");
    EXPECT_EQ(result, "Hola qué tal estás.");
}

TEST_F(TextPostProcessorTest, AppendsAsciiPeriodForIncompleteFrenchSentence) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("Ça va bien", "fr");
    EXPECT_EQ(result, "Ça va bien.");
}

TEST_F(TextPostProcessorTest, AppendsFullwidthFullStopForIncompleteJapanese) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("今日は天気がいい", "ja");
    EXPECT_EQ(result, "今日は天気がいい。");
}

TEST_F(TextPostProcessorTest, EmptyInputReturnsEmpty) {
    TextPostProcessor proc;
    QString result = proc.addAutoPunctuation("", "zh");
    EXPECT_TRUE(result.isEmpty());
}

// --- Term replacement integration with postProcess ---
TEST_F(TextPostProcessorTest, FullPostProcessAppliesRulesThenPunctuation) {
    TextPostProcessor proc;
    proc.setReplaceRules("hi=>hello");
    proc.setLanguage("en");
    QString result = proc.postProcess("hi world");
    EXPECT_EQ(result, "hello world.");
}

TEST_F(TextPostProcessorTest, FullPostProcessNoRulesJustPunctuation) {
    TextPostProcessor proc;
    proc.setReplaceRules("");
    proc.setLanguage("en");
    QString result = proc.postProcess("test sentence");
    EXPECT_EQ(result, "test sentence.");
}

// --- File transcription: segment ends are not sentence ends ---
TEST_F(TextPostProcessorTest, AutoPunctuationOffKeepsSegmentTextAsIs) {
    TextPostProcessor proc;
    proc.setAutoPunctuation(false);
    proc.setLanguage("zh");
    EXPECT_EQ(proc.postProcess("有些人肯定地说："), "有些人肯定地说：");
    EXPECT_EQ(proc.postProcess("今天天气很好"), "今天天气很好");
}

TEST_F(TextPostProcessorTest, AutoPunctuationOffStillAppliesReplaceRules) {
    TextPostProcessor proc;
    proc.setAutoPunctuation(false);
    proc.setReplaceRules("hi=>hello");
    EXPECT_EQ(proc.postProcess("hi world"), "hello world");
}

TEST_F(TextPostProcessorTest, AutoPunctuationOnIsDefault) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_EQ(proc.postProcess("今天天气很好"), "今天天气很好。");
}

TEST_F(TextPostProcessorTest, FillerRemovalSkippedInFileMode) {
    TextPostProcessor file;
    file.setAutoPunctuation(false);
    file.setLanguage("zh");
    EXPECT_EQ(file.postProcess("嗯，今天天气很好。"), "嗯，今天天气很好。");
}

TEST_F(TextPostProcessorTest, ChineseDictationRemovesFillerWords) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_EQ(proc.postProcess("嗯，今天天气很好。"), "今天天气很好。");
    EXPECT_EQ(proc.postProcess("今天，嗯，天气很好。"), "今天，天气很好。");
    EXPECT_EQ(proc.postProcess("呃呃我觉得可以。"), "我觉得可以。");
    EXPECT_EQ(proc.postProcess("好的嗯。"), "好的。");
    EXPECT_EQ(proc.postProcess("啊，我知道了。"), "我知道了。");
    EXPECT_EQ(proc.postProcess("好的，啊。"), "好的，");
}

TEST_F(TextPostProcessorTest, ChineseFillerRemovalKeepsRealWords) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_EQ(proc.postProcess("是啊，没错。"), "是啊，没错。");
    EXPECT_EQ(proc.postProcess("啊这个方案不错。"), "啊这个方案不错。");
    EXPECT_EQ(proc.postProcess("太棒了啊！"), "太棒了啊！");
}

TEST_F(TextPostProcessorTest, FillerRemovalOnlyForChinese) {
    TextPostProcessor proc;
    proc.setLanguage("ja");
    EXPECT_EQ(proc.postProcess("嗯、今日は天気がいい。"), "嗯、今日は天気がいい。");
}

TEST_F(TextPostProcessorTest, PureFillerBecomesEmpty) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_TRUE(proc.postProcess("嗯。").isEmpty());
}
