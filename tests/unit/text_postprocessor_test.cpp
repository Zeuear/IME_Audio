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

TEST_F(TextPostProcessorTest, ChineseSentenceFinalParticlesPickTheMark) {
    TextPostProcessor proc;
    for (const char* text : { "你好吗", "这是什么", "真的嘛", "你呢" })
        EXPECT_TRUE(proc.addAutoPunctuation(text, "zh").endsWith(QStringLiteral("？"))) << text;
    for (const char* text : { "好啊", "快走呀", "厉害哇", "下雨啦" })
        EXPECT_TRUE(proc.addAutoPunctuation(text, "zh").endsWith(QStringLiteral("！"))) << text;
}

TEST_F(TextPostProcessorTest, EnglishGuessUsesWholeWordsNotSubstrings) {
    TextPostProcessor proc;
    EXPECT_EQ(proc.addAutoPunctuation("Show me the file", "en"), "Show me the file.");
    EXPECT_EQ(proc.addAutoPunctuation("The room is bright", "en"), "The room is bright.");
    EXPECT_EQ(proc.addAutoPunctuation("Somewhat greater than before", "en"), "Somewhat greater than before.");
    EXPECT_EQ(proc.addAutoPunctuation("Do it now", "en"), "Do it now.");
    EXPECT_EQ(proc.addAutoPunctuation("Can you hear me", "en"), "Can you hear me?");
    EXPECT_EQ(proc.addAutoPunctuation("That is awesome", "en"), "That is awesome!");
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
    EXPECT_EQ(proc.postProcess("好的嗯。"), "好的");
    EXPECT_EQ(proc.postProcess("啊，我知道了。"), "我知道了");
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

// Qwen3-ASR 首音节被削时会把首字吐成标点，不能原样打进前台窗口
TEST_F(TextPostProcessorTest, LeadingPunctuationFromTheRecognizerIsDropped) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_EQ(proc.postProcess("，今天天气很好。"), "今天天气很好。");
    EXPECT_EQ(proc.postProcess("。。 我觉得可以"), "我觉得可以。");
    EXPECT_EQ(proc.postProcess("、好的。"), "好的");
    proc.setLanguage("en");
    EXPECT_EQ(proc.postProcess(", so we went home."), "so we went home.");
    EXPECT_EQ(proc.postProcess("... and then"), "and then.");
}

TEST_F(TextPostProcessorTest, LeadingPunctuationIsDroppedInFileModeToo) {
    TextPostProcessor file;
    file.setAutoPunctuation(false);
    file.setLanguage("ja");
    EXPECT_EQ(file.postProcess("、今日は天気がいい。"), "今日は天気がいい。");
}

TEST_F(TextPostProcessorTest, LegitimateLeadingMarksAreKept) {
    TextPostProcessor proc;
    proc.setLanguage("es");
    EXPECT_EQ(proc.postProcess("¿Qué hora es?"), "¿Qué hora es?");
    proc.setLanguage("en");
    EXPECT_EQ(proc.postProcess("\"Hello,\" he said."), "\"Hello,\" he said.");
    EXPECT_EQ(proc.postProcess(".5 liters of water."), ".5 liters of water.");
}

// 阿拉伯语/印地语等的字母和句首合法字符不受影响，它们自己的标点也照剥
TEST_F(TextPostProcessorTest, NonCjkScriptsKeepTheirLettersAndLoseOnlyLeadingMarks) {
    TextPostProcessor proc;
    proc.setLanguage("ar");
    EXPECT_EQ(proc.postProcess(QString::fromUtf8("مرحبا بالعالم.")), QString::fromUtf8("مرحبا بالعالم."));
    EXPECT_EQ(proc.postProcess(QString::fromUtf8("، مرحبا بالعالم.")), QString::fromUtf8("مرحبا بالعالم."));
    EXPECT_EQ(proc.postProcess(QString::fromUtf8("؟ كيف حالك؟")), QString::fromUtf8("كيف حالك؟"));
    proc.setLanguage("hi");
    EXPECT_EQ(proc.postProcess(QString::fromUtf8("। नमस्ते दुनिया।")), QString::fromUtf8("नमस्ते दुनिया।"));
    proc.setLanguage("ru");
    EXPECT_EQ(proc.postProcess(QString::fromUtf8("— Привет, мир.")), QString::fromUtf8("— Привет, мир."));
}

TEST_F(TextPostProcessorTest, PunctuationOnlyResultBecomesEmpty) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_TRUE(proc.postProcess("。").isEmpty());
    EXPECT_TRUE(proc.postProcess("，。").isEmpty());
}

TEST_F(TextPostProcessorTest, PureFillerBecomesEmpty) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_TRUE(proc.postProcess("嗯。").isEmpty());
}

// 引号里的「嗯」「啊」是台词，删了会留下“。”（Utterance #8 实录）
TEST_F(TextPostProcessorTest, FillersInsideQuotesAreDialogueAndKept) {
    TextPostProcessor proc;
    proc.setLanguage("zh");
    EXPECT_EQ(proc.postProcess("蔡永龙抹挲着下巴，沉声说道：“嗯。”王平点了点头。"),
              "蔡永龙抹挲着下巴，沉声说道：“嗯。”王平点了点头。");
    EXPECT_EQ(proc.postProcess("王平很是随意地说道：“啊，一般扑街作者才会嘴硬。”"),
              "王平很是随意地说道：“啊，一般扑街作者才会嘴硬。”");
    EXPECT_EQ(proc.postProcess("嗯，他说：“嗯，好的。”然后，嗯，走了。"),
              "他说：“嗯，好的。”然后，走了。");
    EXPECT_EQ(proc.postProcess("他开口道：“嗯，"), "他开口道：“嗯，");
}

// --- 短语不补/剥默认句号 ---
TEST_F(TextPostProcessorTest, ShortChinesePhraseGetsNoFullStop) {
    TextPostProcessor proc;
    EXPECT_EQ(proc.addAutoPunctuation("好的", "zh"), "好的");
    EXPECT_EQ(proc.addAutoPunctuation("好的。", "zh"), "好的");
    EXPECT_EQ(proc.addAutoPunctuation("没问题", "zh"), "没问题");
    EXPECT_EQ(proc.addAutoPunctuation("你好吗", "zh"), "你好吗？");
    EXPECT_EQ(proc.addAutoPunctuation("好啊", "zh"), "好啊！");
    EXPECT_EQ(proc.addAutoPunctuation("我知道了", "zh"), "我知道了");
    EXPECT_EQ(proc.addAutoPunctuation("我知道了吧", "zh"), "我知道了吧。");
}

TEST_F(TextPostProcessorTest, SingleEnglishWordGetsNoPeriod) {
    TextPostProcessor proc;
    EXPECT_EQ(proc.addAutoPunctuation("Okay", "en"), "Okay");
    EXPECT_EQ(proc.addAutoPunctuation("Okay.", "en"), "Okay");
    EXPECT_EQ(proc.addAutoPunctuation("Hello world", "en"), "Hello world.");
}
