// Ollama 模型下载：/api/pull 流式进度解析、模型名比较、推荐模型表、下拉框旁下载按钮的显示状态
#include <gtest/gtest.h>

#include "services/ollama/OllamaCatalog.h"
#include "services/ollama/OllamaClient.h"
#include "ui/controls/ModelComboBox.h"

TEST(OllamaPullStream, ParsesCompleteLinesAndKeepsPartialTail) {
    QByteArray buf = R"({"status":"pulling manifest"}
{"status":"pulling abc","digest":"sha256:abc","total":2000,"completed":500}
{"status":"pull)";
    const auto events = OllamaClient::takePullEvents(buf);
    ASSERT_EQ(events.size(), 2);
    EXPECT_EQ(events[0].status, QStringLiteral("pulling manifest"));
    EXPECT_EQ(events[0].total, -1);
    EXPECT_EQ(events[1].total, 2000);
    EXPECT_EQ(events[1].completed, 500);
    // 半行留在缓冲区，等下一块数据拼完整
    EXPECT_EQ(buf, QByteArray(R"({"status":"pull)"));
}

TEST(OllamaPullStream, RecognizesSuccessAndError) {
    QByteArray buf = "{\"status\":\"success\"}\n{\"error\":\"pull model manifest: file does not exist\"}\n";
    const auto events = OllamaClient::takePullEvents(buf);
    ASSERT_EQ(events.size(), 2);
    EXPECT_TRUE(events[0].success);
    EXPECT_FALSE(events[1].success);
    EXPECT_EQ(events[1].error, QStringLiteral("pull model manifest: file does not exist"));
    EXPECT_TRUE(buf.isEmpty());
}

TEST(OllamaModelName, ImplicitLatestTagAndCaseInsensitive) {
    EXPECT_TRUE(OllamaClient::sameModel("qwen3", "qwen3:latest"));
    EXPECT_TRUE(OllamaClient::sameModel("Qwen3:8B", "qwen3:8b"));
    EXPECT_FALSE(OllamaClient::sameModel("qwen3:8b", "qwen3:4b"));
    // hf.co 路径里的斜杠不能被当成标签分隔
    EXPECT_TRUE(OllamaClient::sameModel("hf.co/IndexTeam/Index-Translate-9B-GGUF",
                                        "hf.co/indexteam/index-translate-9b-gguf:latest"));
}

TEST(OllamaCatalog, SplitsRecommendationsByPurpose) {
    const QStringList translate = ollamaCatalogNames(OllamaPurpose::Translate);
    const QStringList polish = ollamaCatalogNames(OllamaPurpose::Polish);
    EXPECT_TRUE(translate.contains("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q4_K_M"));
    EXPECT_FALSE(polish.contains("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q4_K_M"));
    EXPECT_FALSE(polish.isEmpty());
    EXPECT_EQ(ollamaCatalogSize("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q4_K_M"), QStringLiteral("5.8 GB"));
    EXPECT_TRUE(translate.contains("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q3_K_M"));
    EXPECT_EQ(ollamaCatalogSize("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q3_K_M"), QStringLiteral("4.7 GB"));
}

TEST(OllamaCatalog, DisplayNameComesFromTheCatalog) {
    EXPECT_EQ(ollamaDisplayName("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q4_K_M"), QStringLiteral("Index Translate 9B Q4"));
    EXPECT_EQ(ollamaDisplayName("qwen3:8b"), QStringLiteral("qwen3:8b"));
}

TEST(ModelComboBoxBadge, ReflectsDownloadState) {
    using State = ModelComboBox::Badge::State;
    OllamaClient client(nullptr);
    ModelComboBox combo;
    combo.setClient(&client);
    combo.setActive(true);
    const QString model = QStringLiteral("hf.co/IndexTeam/Index-Translate-9B-GGUF:Q3_K_M");
    EXPECT_EQ(combo.badgeFor(model).state, State::None);

    combo.setInstalled({ "qwen3:8b" });
    EXPECT_EQ(combo.badgeFor("qwen3:8b").state, State::Installed);
    EXPECT_EQ(combo.badgeFor(model).state, State::Missing);
    EXPECT_EQ(combo.badgeFor(model).text, QStringLiteral("4.7 GB"));

    emit client.pullProgress(model, 62, 100, {});
    EXPECT_EQ(combo.badgeFor(model).state, State::Busy);
    EXPECT_EQ(combo.badgeFor(model).text, QStringLiteral("62%"));
    emit client.pullFinished(model, true, false, {});
    EXPECT_EQ(combo.badgeFor(model).state, State::Installed);

    emit client.serviceChecked(false, {});
    EXPECT_EQ(combo.badgeFor(model).state, State::None);
}

TEST(ModelComboBoxBadge, FinishUnderAnotherSpellingClearsProgress) {
    using State = ModelComboBox::Badge::State;
    OllamaClient client(nullptr);
    ModelComboBox combo;
    combo.setClient(&client);
    combo.setActive(true);
    combo.setInstalled({});

    emit client.pullProgress(QStringLiteral("foo"), 10, 100, {});
    emit client.pullFinished(QStringLiteral("foo:latest"), false, true, {});
    EXPECT_EQ(combo.badgeFor(QStringLiteral("foo")).state, State::Missing);
}
