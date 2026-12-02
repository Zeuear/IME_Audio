#include "ModelBenchmarks.h"
#include "utils/Logger.h"
#include <QFile>
#include <QJsonDocument>
#include <QtGlobal>
#include <cmath>
#include <iterator>

namespace {
double roundTenth(double v)
{
    return qRound(v * 10.0) / 10.0;
}
}

const QJsonObject& ModelBenchmarks::languages()
{
    static const QJsonObject langs = [] {
        QFile f(QStringLiteral(":/model_benchmarks.json"));
        if (!f.open(QIODevice::ReadOnly)) {
            LOG_WARN("Model benchmark data not found in resources");
            return QJsonObject{};
        }
        return parseLanguages(f.readAll());
    }();
    return langs;
}

QJsonObject ModelBenchmarks::parseLanguages(const QByteArray& json)
{
    return QJsonDocument::fromJson(json).object().value(QStringLiteral("languages")).toObject();
}

std::optional<ModelBenchmarks::Score> ModelBenchmarks::find(const QJsonObject& languages, const QString& language, const QString& repoId)
{
    const QJsonObject s = languages.value(language).toObject().value(repoId).toObject();
    if (s.isEmpty()) return std::nullopt;
    Score r{ s.value("score").toDouble(), s.value("rtf").toDouble(), s.value("metric").toString() };
    const QJsonObject sc = s.value("scenarios").toObject();
    auto scenario = [&sc](const char* name) {
        const QJsonValue v = sc.value(QLatin1String(name)).toObject().value("score");
        return v.isDouble() ? v.toDouble() : -1.0;
    };
    r.longScore = scenario("long");
    r.shortScore = scenario("short");
    r.noisyScore = scenario("noisy");
    r.unstable = s.value("unstable").toBool();
    r.weak = s.value("weak").toBool();
    return r;
}

std::optional<ModelBenchmarks::Score> ModelBenchmarks::find(const QString& language, const QString& repoId)
{
    return find(languages(), language, repoId);
}

bool ModelBenchmarks::isUsable(const QJsonObject& languages, const QString& language, const QString& repoId)
{
    const auto s = find(languages, language, repoId);
    return !s || accuracyRating(s->score) >= kMinUsableRating;
}

bool ModelBenchmarks::isUsable(const QString& language, const QString& repoId)
{
    return isUsable(languages(), language, repoId);
}

double ModelBenchmarks::accuracyRating(double score)
{
    struct Anchor { double score, rating; };
    static const Anchor kAnchors[] = {{30, 1.0}, {60, 2.0}, {75, 3.0}, {85, 4.0}, {95, 5.0}};
    if (score <= kAnchors[0].score) return 1.0;
    for (size_t i = 1; i < std::size(kAnchors); ++i) {
        if (score <= kAnchors[i].score) {
            const Anchor& a = kAnchors[i - 1];
            const Anchor& b = kAnchors[i];
            return roundTenth(a.rating + (b.rating - a.rating) * (score - a.score) / (b.score - a.score));
        }
    }
    return 5.0;
}

// 模型速度跨度达几十倍，线性映射会把多数挤在同一端
double ModelBenchmarks::speedRating(double rtf)
{
    constexpr double kFastRtf = 0.02;
    if (rtf <= kFastRtf) return 5.0;
    return roundTenth(qBound(1.0, 1.0 + 4.0 * std::log(1.0 / rtf) / std::log(1.0 / kFastRtf), 5.0));
}
