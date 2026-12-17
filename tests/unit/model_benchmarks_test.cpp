#include <gtest/gtest.h>

#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>

#include "sherpa/ModelBenchmarks.h"

namespace {
QJsonObject bundledLanguages()
{
    QFile f(QStringLiteral(IME_AUDIO_RESOURCES_DIR "/model_benchmarks.json"));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return ModelBenchmarks::parseLanguages(f.readAll());
}

QJsonObject oneScore(const QString& language, const QString& repo, double score)
{
    const QByteArray json = QStringLiteral(R"({"languages":{"%1":{"%2":{"score":%3,"rtf":0.1,"metric":"wer"}}}})")
                                .arg(language, repo).arg(score).toUtf8();
    return ModelBenchmarks::parseLanguages(json);
}
}

// 界面上的准确度分数由这条折线算出；锚点变了，可用门槛对应的实测分也会跟着变
TEST(ModelBenchmarksTest, AccuracyRatingFollowsAnchors) {
    EXPECT_DOUBLE_EQ(ModelBenchmarks::accuracyRating(20), 1.0);
    EXPECT_DOUBLE_EQ(ModelBenchmarks::accuracyRating(60), 2.0);
    EXPECT_DOUBLE_EQ(ModelBenchmarks::accuracyRating(75), 3.0);
    EXPECT_DOUBLE_EQ(ModelBenchmarks::accuracyRating(85), 4.0);
    EXPECT_DOUBLE_EQ(ModelBenchmarks::accuracyRating(99), 5.0);
}

// 门槛按界面显示的分数判断（kMinUsableRating = 3）：折线里 75 分是 3.0，
// 74.8 显示为 3.0 要保留，74.2 显示为 2.9 要隐藏
TEST(ModelBenchmarksTest, UsableWhenDisplayedRatingReachesThreshold) {
    EXPECT_DOUBLE_EQ(ModelBenchmarks::kMinUsableRating, 3.0);
    EXPECT_TRUE(ModelBenchmarks::isUsable(oneScore("Punjabi", "m", 74.8), "Punjabi", "m"));
    EXPECT_FALSE(ModelBenchmarks::isUsable(oneScore("Russian", "m", 74.2), "Russian", "m"));
}

// 没有实测数据的组合不能判它差，照常列出
TEST(ModelBenchmarksTest, UnmeasuredModelIsUsable) {
    const QJsonObject langs = oneScore("Chinese", "measured", 50);
    EXPECT_TRUE(ModelBenchmarks::isUsable(langs, "Chinese", "unmeasured"));
    EXPECT_TRUE(ModelBenchmarks::isUsable(langs, "Basque", "measured"));
    EXPECT_FALSE(ModelBenchmarks::find(langs, "Basque", "measured").has_value());
}

// 随程序发布的基准数据：用户确认过的取舍，数据重测后结论变了这里会提醒
TEST(ModelBenchmarksTest, BundledDataDropsKnownPoorModels) {
    const QJsonObject langs = bundledLanguages();
    ASSERT_FALSE(langs.isEmpty());
    // 中文 Whisper base 68.6（2.6 分）不再列出
    EXPECT_FALSE(ModelBenchmarks::isUsable(langs, "Chinese", "csukuangfj/sherpa-onnx-whisper-base"));
    // 菲律宾语 Qwen3-ASR 57.0 不列出，专用的 NeMo FastConformer 保留
    EXPECT_FALSE(ModelBenchmarks::isUsable(langs, "Tagalog", "k2-fsa/sherpa-onnx-qwen3-asr-0.6B-int8-2026-03-25"));
    EXPECT_TRUE(ModelBenchmarks::isUsable(langs, "Tagalog", "LukeJacob2023/sherpa-onnx-stt_tl_fastconformer_hybrid_large"));
    // 西班牙语 Parakeet 97.1 保留
    EXPECT_TRUE(ModelBenchmarks::isUsable(langs, "Spanish", "csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8"));
}

// 场景基准写入的分项分与标记要能读出；旧数据（没有 scenarios）退回无分项
TEST(ModelBenchmarksTest, ReadsScenarioScoresAndFlags) {
    const QJsonObject langs = ModelBenchmarks::parseLanguages(R"({"languages":{"French":{
        "new":{"score":89.2,"rtf":0.05,"metric":"wer","unstable":true,
               "scenarios":{"long":{"score":92.6},"short":{"score":88.5},"noisy":{"score":86.6}}},
        "old":{"score":90.0,"rtf":0.05,"metric":"wer"}}}})");
    const auto n = ModelBenchmarks::find(langs, "French", "new");
    ASSERT_TRUE(n.has_value());
    EXPECT_TRUE(n->hasScenarios());
    EXPECT_DOUBLE_EQ(n->shortScore, 88.5);
    EXPECT_TRUE(n->unstable);
    EXPECT_FALSE(n->weak);
    const auto o = ModelBenchmarks::find(langs, "French", "old");
    ASSERT_TRUE(o.has_value());
    EXPECT_FALSE(o->hasScenarios());
}

// 注册表按 repoId 查描述符、按 repoId 定安装目录：同一 id 配不同模型文件时只有一条生效，
// 曾导致印地语多语言版加载尼泊尔语权重。同仓库多份权重要用 "@后缀" 区分 id
TEST(ModelBenchmarksTest, OneModelFilePerRegisteredRepoId) {
    QFile f(QStringLiteral(IME_AUDIO_RESOURCES_DIR "/../src/sherpa/SherpaConfig.cpp"));
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    static const QRegularExpression row(QStringLiteral(
        R"re(\{"([^"]+)",\s*\{ModelArch::\w+,\s*SingleFileModelFiles\{\.modelFile = "([^"]+)")re"));
    QHash<QString, QString> fileOf;
    auto it = row.globalMatch(QString::fromUtf8(f.readAll()));
    while (it.hasNext()) {
        const auto m = it.next();
        const QString id = m.captured(1), file = m.captured(2);
        if (fileOf.contains(id)) EXPECT_EQ(fileOf[id].toStdString(), file.toStdString()) << id.toStdString();
        else fileOf.insert(id, file);
    }
    EXPECT_GT(fileOf.size(), 10);
}
