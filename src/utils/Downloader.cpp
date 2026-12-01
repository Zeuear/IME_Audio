#include "Downloader.h"
#include <QDir>
#include <QFileInfo>
#include <QNetworkRequest>
#include "utils/Logger.h"
#include "utils/ReplyLog.h"

Downloader::Downloader(QNetworkAccessManager* nam, QObject* parent) : QObject(parent), m_nam(nam)
{
    m_stallTimer.setSingleShot(true);
    connect(&m_stallTimer, &QTimer::timeout, this, [this]() {
        LOG_WARN(QString("Download stalled: %1").arg(m_fileName));
        failAndCleanup("下载超时：长时间没有收到数据");
    });
}

Downloader::~Downloader()
{
    cancel();
}

bool Downloader::isRunning() const
{
    return m_reply != nullptr;
}

void Downloader::start(const QUrl& url, const QString& savePath)
{
    cancel(); 

    m_savePath = savePath;
    m_tmpPath = savePath + ".part"; 
    m_fileName = QFileInfo(savePath).fileName();
    m_bytesReceived = 0;
    m_bytesTotal = -1;
    m_bytesAtLastTick = 0;

    QDir().mkpath(QFileInfo(savePath).absolutePath());

    m_file.setFileName(m_tmpPath);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        LOG_WARN(QString("Download cannot create file: %1").arg(m_tmpPath));
        emit error("无法创建文件: " + m_tmpPath);
        return;
    }

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    // 强制 HTTP/1.1：部分模型服务器（HuggingFace 等）与 Qt 的 HTTP/2 握手失败（ProtocolError）。
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    if (!m_userAgent.isEmpty()) req.setRawHeader("User-Agent", m_userAgent);

    m_reply = m_nam->get(req);

    connect(m_reply, &QIODevice::readyRead, this, &Downloader::onReadyRead);
    connect(m_reply, &QNetworkReply::downloadProgress, this, &Downloader::onDownloadProgress);
    connect(m_reply, &QNetworkReply::finished, this, &Downloader::onFinished);

    m_speedTimer.start();
    if (m_stallTimeoutMs > 0) m_stallTimer.start(m_stallTimeoutMs);
}

void Downloader::cancel()
{
    releaseReply();
    if (m_file.isOpen()) {
        m_file.close();
    }
    if (!m_tmpPath.isEmpty() && QFile::exists(m_tmpPath)) {
        QFile::remove(m_tmpPath);
    }
    // 析构会再调一次，不能误删别的下载器的同名临时文件
    m_tmpPath.clear();
}

void Downloader::releaseReply()
{
    m_stallTimer.stop();
    if (m_reply) {
        // 先断开再 abort：出错/超时时连接可能还开着，不中止会继续下载；断开避免回调重入
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void Downloader::failAndCleanup(const QString& msg)
{
    cancel();
    emit error(msg);
}

void Downloader::onReadyRead()
{
    if (!m_reply || !m_file.isOpen())
        return;
    if (m_stallTimeoutMs > 0) m_stallTimer.start(m_stallTimeoutMs);

    const QByteArray chunk = m_reply->readAll();
    if (!chunk.isEmpty()) {
        qint64 written = m_file.write(chunk);
        if (written != chunk.size()) {
            LOG_WARN(QString("Download cannot write file: %1").arg(m_tmpPath));
            failAndCleanup("写入文件失败: " + m_tmpPath);
            return;
        }
        m_bytesReceived += written;
    }
}

void Downloader::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    m_bytesTotal = bytesTotal;

    double speed = 0.0;
    qint64 elapsedMs = m_speedTimer.elapsed();
    if (elapsedMs > 0) {
        qint64 deltaBytes = bytesReceived - m_bytesAtLastTick;
        speed = deltaBytes * 1000.0 / elapsedMs;
    }
    m_bytesAtLastTick = bytesReceived;
    m_speedTimer.restart();

    emit progress(m_fileName, bytesReceived, bytesTotal, speed);
}

void Downloader::onFinished()
{
    if (!m_reply)
        return;

    if (m_reply->error() != QNetworkReply::NoError) {
        LOG_WARN(QString("Download failed: %1 (%2)").arg(m_fileName, replyLogText(m_reply)));
        failAndCleanup(m_reply->errorString());
        return;
    }

    const QByteArray remain = m_reply->readAll();
    if (!remain.isEmpty()) {
        m_file.write(remain);
        m_bytesReceived += remain.size();
    }
    m_file.close();

    if (m_verifier) {
        const QString verifyError = m_verifier(m_tmpPath);
        if (!verifyError.isEmpty()) {
            LOG_WARN(QString("Download verification failed: %1").arg(m_fileName));
            failAndCleanup(verifyError);
            return;
        }
    }

    if (QFile::exists(m_savePath)) {
        QFile::remove(m_savePath);
    }
    if (!QFile::rename(m_tmpPath, m_savePath)) {
        releaseReply();
        LOG_WARN(QString("Download cannot rename file: %1 -> %2").arg(m_tmpPath, m_savePath));
        emit error("重命名文件失败: " + m_tmpPath + " -> " + m_savePath);
        return;
    }

    m_tmpPath.clear();
    releaseReply();
    emit finished(m_savePath);
}