#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTextStream>

#include "services/eou/EouTokenizer.h"
#ifdef Q_OS_WIN
#include "services/eou/EouClassifier.h"
#endif

namespace {
const QString kMeta = QStringLiteral("▁");

// 设置 IMEAUDIO_EOU_MODEL_DIR 指向 eou_export.py 的输出目录时，跑与 Python 的逐条对照
QString modelDir()
{
    return qEnvironmentVariable("IMEAUDIO_EOU_MODEL_DIR");
}

QList<QStringList> readTsv(const QString& path)
{
    QList<QStringList> rows;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return rows;
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    while (!in.atEnd()) rows << in.readLine().split('\t');
    return rows;
}

EouTokenizer tinyVocab()
{
    EouTokenizer t;
    t.addPiece(kMeta, -2.0, 10);
    t.addPiece(kMeta + "a", -1.0, 11);
    t.addPiece("b", -1.5, 12);
    t.addPiece(kMeta + "ab", -2.0, 13);
    t.addPiece("c", -1.0, 14);
    return t;
}
}

TEST(EouTokenizerTest, PicksHighestScoringSegmentation) {
    const EouTokenizer t = tinyVocab();
    // ▁ab 一个 piece（-2.0）优于 ▁a + b（-2.5）
    EXPECT_EQ(t.encode("ab"), (std::vector<int64_t>{ 0, 13, 2 }));
    EXPECT_EQ(t.encode("ac"), (std::vector<int64_t>{ 0, 11, 14, 2 }));
}

TEST(EouTokenizerTest, EachWordGetsMetaPrefix) {
    const EouTokenizer t = tinyVocab();
    EXPECT_EQ(t.encode("a ab"), (std::vector<int64_t>{ 0, 11, 13, 2 }));
}

TEST(EouTokenizerTest, UnknownRunsFuseWithinWordOnly) {
    const EouTokenizer t = tinyVocab();
    EXPECT_EQ(t.encode("axyc"), (std::vector<int64_t>{ 0, 11, EouTokenizer::kUnk, 14, 2 }));
    EXPECT_EQ(t.encode("ax ax"), (std::vector<int64_t>{ 0, 11, 3, 11, 3, 2 }));
}

TEST(EouTokenizerTest, KeepsTailWhenTooLong) {
    const EouTokenizer t = tinyVocab();
    EXPECT_EQ(t.encode("a a ab", 4), (std::vector<int64_t>{ 0, 11, 13, 2 }));
}

TEST(EouTokenizerTest, NormalizeStripsPunctuationAndLowercasesLatinOnly) {
    EXPECT_EQ(EouTokenizer::normalize(QStringLiteral("Hello,  World!")), QStringLiteral("hello world"));
    EXPECT_EQ(EouTokenizer::normalize(QStringLiteral("我用 OK，好的。")), QStringLiteral("我用 OK好的"));
    EXPECT_EQ(EouTokenizer::normalize(QStringLiteral("ＡＢＣ１２３")), QStringLiteral("abc123"));
}

TEST(EouTokenizerTest, MatchesPythonOnExportedCases) {
    if (modelDir().isEmpty()) GTEST_SKIP() << "IMEAUDIO_EOU_MODEL_DIR not set";
    EouTokenizer t;
    ASSERT_TRUE(t.load(QDir(modelDir()).absoluteFilePath("vocab.tsv")));
    const auto rows = readTsv(QDir(modelDir()).absoluteFilePath("tok_cases.tsv"));
    ASSERT_GT(rows.size(), 1000);
    int normBad = 0, idsBad = 0;
    for (const QStringList& r : rows) {
        ASSERT_EQ(r.size(), 3);
        if (EouTokenizer::normalize(r[0]) != r[1]) {
            if (++normBad <= 5) ADD_FAILURE() << "normalize: " << r[0].toStdString();
        }
        std::vector<int64_t> want;
        for (const QString& id : r[2].split(' ')) want.push_back(id.toLongLong());
        if (t.encode(r[1]) != want) {
            if (++idsBad <= 5) ADD_FAILURE() << "encode: " << r[1].toStdString();
        }
    }
    EXPECT_EQ(normBad, 0);
    EXPECT_EQ(idsBad, 0);
}

#ifdef Q_OS_WIN
TEST(EouClassifierTest, MatchesPythonProbabilities) {
    if (modelDir().isEmpty()) GTEST_SKIP() << "IMEAUDIO_EOU_MODEL_DIR not set";
    EouClassifier c;
    ASSERT_TRUE(c.load(modelDir()));
    const auto rows = readTsv(QDir(modelDir()).absoluteFilePath("prob_cases.tsv"));
    ASSERT_GT(rows.size(), 100);
    double maxDiff = 0;
    QString worst;
    for (const QStringList& r : rows) {
        // 清洗后为空的不送模型，直接按说完处理
        if (EouTokenizer::normalize(r[0]).isEmpty()) continue;
        const float p = c.completeProbability(r[0]);
        ASSERT_GE(p, 0.f);
        const double d = std::abs(double(p) - r[1].toDouble());
        if (d > maxDiff) { maxDiff = d; worst = r[0]; }
    }
    EXPECT_LT(maxDiff, 1e-3) << worst.toStdString();
}
#endif
