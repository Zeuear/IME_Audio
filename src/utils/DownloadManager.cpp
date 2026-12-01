#include "DownloadManager.h"
#include <QFileInfo>
#include <utility>

DownloadManager::DownloadManager(QNetworkAccessManager* nam, QObject* parent) : QObject(parent), m_nam(nam)
{
}

DownloadManager::~DownloadManager()
{
    cancelAll();
}

QString DownloadManager::addTask(const QUrl& url, const QString& savePath, TaskFinishedCallback onComplete, TaskErrorCallback onError)
{
    DownloadTask* task = new DownloadTask(url, savePath);
    task->onComplete = onComplete;
    task->onError = onError;
    m_tasks.append(task);
    m_queue.enqueue(task);

    emit taskAdded(task);
    emit queueChanged();

    // 先取出 id 再启动：同步失败时 startNext 会删掉 task，之后读 task->id 是悬垂访问（0xc0000374 崩溃）。
    const QString id = task->id;
    startNext();
    return id;
}

void DownloadManager::startNext()
{
    if (m_downloader || m_queue.isEmpty()) {
        return;
    }

    DownloadTask* task = m_queue.dequeue();
    task->status = TaskStatus::Downloading;
    m_active = task;

    m_downloader = new Downloader(m_nam);
    connect(m_downloader, &Downloader::progress, this, [this, task](const QString&, qint64 rec, qint64 tot, double spd){
        task->received = rec;
        task->total = tot;
        task->speed = spd;
        emit taskProgress(task->id, rec, tot, spd);

        if (!task->groupId.isEmpty()) {
            updateGroupOnProgress(task, rec, tot);
        }
    });

    connect(m_downloader, &Downloader::finished, this, &DownloadManager::onDownloaderFinished);
    connect(m_downloader, &Downloader::error, this, &DownloadManager::onDownloaderError);

    // 必须是最后一句：同步失败时 task 已被删除
    m_downloader->start(task->url, task->savePath);
}

// m_active 先清空，免得组信号里的 cancelGroup 删掉正在收尾的任务
void DownloadManager::onDownloaderFinished(const QString& savePath)
{
    DownloadTask* task = std::exchange(m_active, nullptr);
    if (task) {
        task->status = TaskStatus::Finished;
        emit taskFinished(task->id, savePath);

        if (!task->groupId.isEmpty()) {
            updateGroupOnFinished(task);
        }

        // 回调在当前线程同步执行，不丢线程池，避免回调里操作 UI 跨线程。
        if (task->onComplete) {
            task->onComplete();
        }
    }
    advance(task);
}

void DownloadManager::onDownloaderError(const QString& error)
{
    DownloadTask* task = std::exchange(m_active, nullptr);
    if (!task) return;

    task->status = TaskStatus::Error;
    task->errorMessage = error;
    emit taskError(task->id, error);

    if (!task->groupId.isEmpty()) {
        updateGroupOnError(task, error);
    }

    if (task->onError) {
        task->onError(error);
    }
    advance(task);
}

void DownloadManager::releaseDownloader()
{
    if (!m_downloader) return;
    m_downloader->disconnect(this);
    m_downloader->cancel();
    m_downloader->deleteLater();
    m_downloader = nullptr;
}

void DownloadManager::advance(DownloadTask* settled)
{
    releaseDownloader();
    startNext();
    emit queueChanged();

    if (settled && m_tasks.removeOne(settled)) {
        delete settled;
    }
}


void DownloadManager::cancelGroup(const QString& groupId)
{
    // 排队中的要同时从任务表删除，否则 tasksInGroup 永远非空、isInstalling 恒真，取消后无法重下。
    for (int i = m_queue.size() - 1; i >= 0; --i) {
        DownloadTask* task = m_queue[i];
        if (task->groupId != groupId) continue;
        m_queue.removeAt(i);
        m_tasks.removeAll(task);
        delete task;
    }

    // 下载中的要释放下载器，否则之后所有下载被 startNext 挡住，队列卡死。
    bool releasedActive = false;
    if (m_active && m_active->groupId == groupId) {
        DownloadTask* task = std::exchange(m_active, nullptr);
        releaseDownloader();
        m_tasks.removeAll(task);
        delete task;
        releasedActive = true;
    }

    m_groups.remove(groupId);
    emit groupFinished(groupId, false);
    emit queueChanged();
    if (releasedActive) startNext();
}


void DownloadManager::cancelAll()
{
    m_queue.clear();
    m_active = nullptr;
    releaseDownloader();
    qDeleteAll(m_tasks);
    m_tasks.clear();
    emit queueChanged();
}

QString DownloadManager::addGroupTask(const QString& groupId, const QString& displayName,
                                      const QUrl& url, const QString& savePath,
                                      TaskFinishedCallback onComplete, TaskErrorCallback onError)
{
    DownloadTask* task = new DownloadTask(url, savePath);
    task->groupId = groupId;
    task->onComplete = onComplete;
    task->onError = onError;
    m_tasks.append(task);
    m_queue.enqueue(task);

    bool isNewGroup = !m_groups.contains(groupId);
    DownloadGroup& group = m_groups[groupId];
    if (isNewGroup) {
        group.groupId = groupId;
        group.displayName = displayName;
    }
    group.totalFiles += 1;

    emit taskAdded(task);
    emit queueChanged();
    emit groupStarted(groupId, group.displayName, group.totalFiles);

    const QString id = task->id;
    startNext();
    return id;
}

void DownloadManager::updateGroupOnProgress(DownloadTask* task, qint64 received, qint64 total)
{
    auto it = m_groups.find(task->groupId);
    if (it == m_groups.end()) return;
    DownloadGroup& group = it.value();

    group.fileReceived[task->id] = received;
    group.fileTotal[task->id] = total;

    qint64 sumReceived = 0, sumTotal = 0;
    for (auto rit = group.fileReceived.constBegin(); rit != group.fileReceived.constEnd(); ++rit) {
        sumReceived += rit.value();
    }
    for (auto tit = group.fileTotal.constBegin(); tit != group.fileTotal.constEnd(); ++tit) {
        sumTotal += tit.value();
    }

    int overallPercent = (sumTotal > 0) ? static_cast<int>(sumReceived * 100 / sumTotal) : 0;
    QString filename = QFileInfo(task->savePath).fileName();

    emit groupFileProgress(task->groupId, task->id, filename, received, total, overallPercent);
}

void DownloadManager::updateGroupOnFinished(DownloadTask* task)
{
    auto it = m_groups.find(task->groupId);
    if (it == m_groups.end()) return;
    DownloadGroup& group = it.value();

    group.finishedFiles += 1;
    QString filename = QFileInfo(task->savePath).fileName();
    emit groupFileFinished(task->groupId, task->id, filename);

    maybeEmitGroupFinished(task->groupId);
}

void DownloadManager::updateGroupOnError(DownloadTask* task, const QString& error)
{
    auto it = m_groups.find(task->groupId);
    if (it == m_groups.end()) return;
    DownloadGroup& group = it.value();

    group.failedFiles += 1;
    QString filename = QFileInfo(task->savePath).fileName();
    emit groupFileError(task->groupId, task->id, filename, error);

    maybeEmitGroupFinished(task->groupId);
}

void DownloadManager::maybeEmitGroupFinished(const QString& groupId)
{
    auto it = m_groups.find(groupId);
    if (it == m_groups.end()) return;
    DownloadGroup& group = it.value();

    int settled = group.finishedFiles + group.failedFiles;
    if (settled >= group.totalFiles) {
        bool success = (group.failedFiles == 0);
        emit groupFinished(groupId, success);
        m_groups.remove(groupId);
    }
}


QList<DownloadTask*> DownloadManager::tasksInGroup(const QString& groupId) const
{
    QList<DownloadTask*> result;
    for (auto* t : m_tasks) {
        if (t->groupId == groupId) result.append(t);
    }
    return result;
}
