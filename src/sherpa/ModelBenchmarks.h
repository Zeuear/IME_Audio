#pragma once
#include <QJsonObject>
#include <QString>
#include <optional>

class ModelBenchmarks {
public:
    struct Score {
        double score = 0;   
        double rtf = 0;
        QString metric;    
        // 场景分（长句/短句/噪声），旧数据没有则为负数；score 已是三者的等权平均
        double longScore = -1;
        double shortScore = -1;
        double noisyScore = -1;
        bool unstable = false;   // 空输出或跳语种率偏高
        bool weak = false;       // 某一场景明显崩溃，被平均分掩盖
        bool hasScenarios() const { return longScore >= 0 && shortScore >= 0 && noisyScore >= 0; }
    };

    static constexpr double kMinUsableRating = 3.5;

    static const QJsonObject& languages();
    static QJsonObject parseLanguages(const QByteArray& json);

    static std::optional<Score> find(const QJsonObject& languages, const QString& language, const QString& repoId);
    static std::optional<Score> find(const QString& language, const QString& repoId);

    static bool isUsable(const QJsonObject& languages, const QString& language, const QString& repoId);
    static bool isUsable(const QString& language, const QString& repoId);

    static double accuracyRating(double score);
    static double speedRating(double rtf);
};
