#include "TtsVoiceInstaller.h"
#include "utils/AppPaths.h"
#include "utils/DownloadManager.h"
#include "utils/ExtractTool.h"
#include "utils/Logger.h"

#include <QDir>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

TtsVoiceInstaller::TtsVoiceInstaller(QNetworkAccessManager* nam, QObject* parent) : QObject(parent)
{
    m_downloads = new DownloadManager(nam, this);
    connect(m_downloads, &DownloadManager::taskProgress, this,
            [this](const QString&, qint64 received, qint64 total, double) {
                if (total > 0) emit progress(int(received * 100 / total));
            });
}

QString TtsVoiceInstaller::voiceDir(const QString& id)
{
    return QDir(AppPaths::sherpaRoot()).absoluteFilePath("tts/" + id);
}

bool TtsVoiceInstaller::isInstalled(const QString& id)
{
    const QDir dir(voiceDir(id));
    return dir.exists("tokens.txt") && !dir.entryList({ "*.onnx" }, QDir::Files).isEmpty();
}

bool TtsVoiceInstaller::isPending(const QString& id) const
{
    if (m_busyId == id) return true;
    for (const TtsVoice& v : m_queue) {
        if (v.id == id) return true;
    }
    return false;
}

void TtsVoiceInstaller::install(const TtsVoice& voice)
{
    if (isPending(voice.id)) return;
    if (isBusy()) {
        m_queue.append(voice);
        return;
    }
    m_busyId = voice.id;

    const QString archive = voiceDir(voice.id) + ".tar.bz2";
    QDir().mkpath(QFileInfo(archive).absolutePath());
    LOG_INFO(QString("Downloading TTS voice %1").arg(voice.id));
    m_downloads->addTask(
        QUrl(TtsVoices::downloadUrl(voice)), archive,
        [this, archive]() { extract(archive); },
        [this](const QString& error) {
            LOG_WARN(QString("TTS voice download failed: %1").arg(error));
            finish(false, QStringLiteral("下载失败，请检查网络：%1").arg(error));
        });
}

void TtsVoiceInstaller::extract(const QString& archive)
{
    emit progress(-1);
    const QString target = voiceDir(m_busyId);

    auto* watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher]() {
        const QString error = watcher->result();
        watcher->deleteLater();
        finish(error.isEmpty(), error.isEmpty() ? QString() : QStringLiteral("解压失败：%1").arg(error));
    });
    // 先解到 .partial 再改名：中途退出不会留下看似已安装的半个模型
    watcher->setFuture(QtConcurrent::run([archive, target]() -> QString {
        const QString partial = target + ".partial";
        QDir(partial).removeRecursively();
        QString error;
        if (!ExtractTool::extractAll(archive, partial, true, nullptr, &error)) {
            QDir(partial).removeRecursively();
            return error.isEmpty() ? QStringLiteral("unknown error") : error;
        }
        ExtractTool::flattenWrapper(partial);
        QDir(target).removeRecursively();
        return QDir().rename(partial, target) ? QString() : QStringLiteral("rename failed");
    }));
}

void TtsVoiceInstaller::finish(bool ok, const QString& cause)
{
    const QString id = m_busyId;
    m_busyId.clear();
    emit finished(id, ok, cause);
    if (!isBusy() && !m_queue.isEmpty()) install(m_queue.takeFirst());
}
