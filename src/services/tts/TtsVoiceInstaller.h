#pragma once
#include <QObject>
#include <QString>
#include "TtsVoices.h"

class DownloadManager;
class QNetworkAccessManager;

// @brief 音色按需下载解压。一次只装一个，其余排队
class TtsVoiceInstaller : public QObject {
    Q_OBJECT
public:
    explicit TtsVoiceInstaller(QNetworkAccessManager* nam, QObject* parent = nullptr);

    static QString voiceDir(const QString& id);
    static bool isInstalled(const QString& id);

    bool isBusy() const { return !m_busyId.isEmpty(); }
    bool isPending(const QString& id) const;
    QString busyId() const { return m_busyId; }
    void install(const TtsVoice& voice);

signals:
    void progress(int percent);   // -1 表示正在解压
    void finished(const QString& id, bool ok, const QString& cause);

private:
    void extract(const QString& archive);
    void finish(bool ok, const QString& cause);

    DownloadManager* m_downloads = nullptr;
    QString m_busyId;
    QList<TtsVoice> m_queue;
};
