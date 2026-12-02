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
    };

    static constexpr double kMinUsableRating = 4.0;

    static const QJsonObject& languages();
    static QJsonObject parseLanguages(const QByteArray& json);

    static std::optional<Score> find(const QJsonObject& languages, const QString& language, const QString& repoId);
    static std::optional<Score> find(const QString& language, const QString& repoId);

    static bool isUsable(const QJsonObject& languages, const QString& language, const QString& repoId);
    static bool isUsable(const QString& language, const QString& repoId);

    static double accuracyRating(double score);
    static double speedRating(double rtf);
};
