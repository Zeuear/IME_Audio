#pragma once
#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QStringList>

class ModelDownloadTracker;


struct ModelInfo {
    QString displayName;
    QString repoId;
    QStringList languages;
    bool installed = false;
    bool builtinPunct = false;
    bool autoLanguage = false; 
    bool benchmarked = false;
    double score = 0;
    double rtf = 0;
    QString metric;
    double longScore = -1;
    double shortScore = -1;
    double noisyScore = -1;
    bool unstable = false;
    bool weak = false;
    int rank = 0;
    QString gpuRepoId;
    bool gpuInstalled = false;
    int gpuSizeMb = 0;
};

class ModelInfoModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role {
        RepoIdRole = Qt::UserRole + 1,
        LanguagesRole,         
        InstalledRole,
        BuiltinPunctRole,
        AutoLanguageRole,
        BenchmarkedRole,
        ScoreRole,
        RtfRole,
        MetricRole,
        ScenarioScoresRole,   // QVariantList [长句, 短句, 噪声]，无场景数据时为空
        BenchmarkFlagsRole,   // bit0 不稳定，bit1 有短板
        AccuracyLevelRole,
        SpeedLevelRole,
        AccuracyRatingRole,
        SpeedRatingRole,
        DownloadStateRole,
        DownloadPercentRole,
        DownloadTextRole,
        GpuStateRole,         
        GpuSizeMbRole,
        DownloadRepoIdRole,    
    };

    enum class SortKey { Default, Accuracy, Speed };

    explicit ModelInfoModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

    void setTracker(ModelDownloadTracker* tracker);
    void setLanguage(const QString& language);
    void setGpuMode(bool gpuMode);
    void refreshInstalled();
    void setSort(SortKey key, Qt::SortOrder order);
    int rowOfDisplayName(const QString& displayName) const;
    // 换语言后默认选哪个：已安装的里实测最准的；一个都没装才取表里第一个（推荐项，需要下载）
    QString preferredDisplayName() const;

private:
    QString downloadRepoOf(const ModelInfo& m) const;

    bool m_gpuMode = false;
    QString m_language;
    QList<ModelInfo> m_items;
    ModelDownloadTracker* m_tracker = nullptr;
};
