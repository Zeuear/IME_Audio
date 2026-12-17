#include <gtest/gtest.h>

#include <QFile>
#include <QRegularExpression>

#include "sherpa/ModelLicenses.h"

namespace {
QJsonObject bundled()
{
    QFile f(QStringLiteral(IME_AUDIO_RESOURCES_DIR "/model_licenses.json"));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return ModelLicenses::parseModels(f.readAll());
}

QJsonObject parse(const char* json)
{
    return ModelLicenses::parseModels(QByteArray(R"({"models":)") + json + "}");
}
}

// 没登记的模型不能被当成可商用，这是登记表的底线
TEST(ModelLicensesTest, UnregisteredModelIsUnverified) {
    const QJsonObject m = parse(R"({"a/b":{"license":"MIT","commercial":"yes","attribution":"notice"}})");
    const auto e = ModelLicenses::find(m, "x/never-registered");
    EXPECT_EQ(e.commercial, ModelLicenses::Commercial::Unverified);
    EXPECT_TRUE(e.license.isEmpty());
}

TEST(ModelLicensesTest, ReadsCommercialAndNonCommercial) {
    const QJsonObject m = parse(R"({
        "ok/model":{"license":"Apache-2.0","commercial":"yes","attribution":"notice"},
        "nc/model":{"license":"CC-BY-NC-4.0","commercial":"no","attribution":"credit"}})");
    const auto ok = ModelLicenses::find(m, "ok/model");
    EXPECT_EQ(ok.commercial, ModelLicenses::Commercial::Yes);
    EXPECT_EQ(ok.license, "Apache-2.0");
    EXPECT_EQ(ok.attribution, "notice");
    EXPECT_EQ(ModelLicenses::find(m, "nc/model").commercial, ModelLicenses::Commercial::No);
}

// 字段缺失、拼错、大小写不对都按未核实，宁可少标不可错标
TEST(ModelLicensesTest, MalformedCommercialFieldIsUnverified) {
    const QJsonObject m = parse(R"({
        "no/field":{"license":"MIT"},
        "typo/value":{"license":"MIT","commercial":"Yes"},
        "bool/value":{"license":"MIT","commercial":true}})");
    for (const char* id : { "no/field", "typo/value", "bool/value" })
        EXPECT_EQ(ModelLicenses::find(m, id).commercial, ModelLicenses::Commercial::Unverified) << id;
}

// 随程序发布的登记表：每条都要有许可名称、明确取值和合法的仓库 ID
TEST(ModelLicensesTest, BundledEntriesAreWellFormed) {
    const QJsonObject all = bundled();
    ASSERT_FALSE(all.isEmpty());
    static const QRegularExpression repo(QStringLiteral("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+(@[a-z]+)?$"));
    for (auto it = all.begin(); it != all.end(); ++it) {
        EXPECT_TRUE(repo.match(it.key()).hasMatch()) << it.key().toStdString();
        const auto e = ModelLicenses::find(all, it.key());
        EXPECT_NE(e.commercial, ModelLicenses::Commercial::Unverified) << it.key().toStdString();
        EXPECT_FALSE(e.license.isEmpty()) << it.key().toStdString();
        EXPECT_FALSE(e.attribution.isEmpty()) << it.key().toStdString();
    }
}

// 核实中发现的仅限非商用模型：GigaAM v1（Attribution-NonCommercial）与 NVIDIA 葡萄牙语（CC-BY-NC-4.0）。
// 同一系列的 GigaAM v2/v3、NVIDIA 德语是可商用的，别在改表时串了
TEST(ModelLicensesTest, BundledNonCommercialModelsAreFlagged) {
    const QJsonObject all = bundled();
    for (const char* id : { "csukuangfj/sherpa-onnx-nemo-ctc-giga-am-russian-2024-10-24",
                            "csukuangfj/sherpa-onnx-nemo-transducer-giga-am-russian-2024-10-24",
                            "csukuangfj/sherpa-onnx-nemo-stt_pt_fastconformer_hybrid_large_pc-int8",
                            "csukuangfj/sherpa-onnx-nemo-transducer-stt_pt_fastconformer_hybrid_large_pc-int8" })
        EXPECT_EQ(ModelLicenses::find(all, id).commercial, ModelLicenses::Commercial::No) << id;
    for (const char* id : { "csukuangfj/sherpa-onnx-nemo-ctc-giga-am-v2-russian-2025-04-19",
                            "csukuangfj/sherpa-onnx-nemo-ctc-giga-am-v3-russian-2025-12-16",
                            "csukuangfj/sherpa-onnx-nemo-stt_de_fastconformer_hybrid_large_pc-int8" })
        EXPECT_EQ(ModelLicenses::find(all, id).commercial, ModelLicenses::Commercial::Yes) << id;
}

// 没有开源许可、训练数据又禁止商用的模型必须落在「仅限非商用」，不能因为查不到许可就回到可商用
TEST(ModelLicensesTest, BundledRestrictedModelsAreNotCommercial) {
    const QJsonObject all = bundled();
    for (const char* id : { "zrjin/icefall-asr-mdcc-zipformer-2024-03-11",
                            "zrjin/icefall-asr-zipformer-multi-zh-en-2023-11-22",
                            "csukuangfj/sherpa-onnx-nemo-fast-conformer-transducer-be-de-en-es-fr-hr-it-pl-ru-uk-20k" }) {
        const auto e = ModelLicenses::find(all, id);
        EXPECT_EQ(e.commercial, ModelLicenses::Commercial::No) << id;
        EXPECT_EQ(e.attribution, "restricted") << id;
    }
}

// 已核对过许可全文的两条自定义许可，数据变动时在这里提醒
TEST(ModelLicensesTest, BundledCustomLicensesAreRecorded) {
    const QJsonObject all = bundled();
    const auto canary = ModelLicenses::find(all, "Sporer/sherpa-onnx-indic-canary-ne-int8");
    EXPECT_EQ(canary.commercial, ModelLicenses::Commercial::Yes);
    EXPECT_EQ(canary.attribution, "indic");
    const auto da = ModelLicenses::find(all, "Sporer/sherpa-onnx-parakeet-rnnt-110m-da-dk-int8");
    EXPECT_EQ(da.commercial, ModelLicenses::Commercial::Yes);
    EXPECT_EQ(da.attribution, "nvidia");
}
