#include "UpdateManager.h"
#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryFile>
#include "utils/Downloader.h"
#include <QDir>
#include <QDebug>
#include <QCoreApplication>
#include <QFileInfo>
#include <QVersionNumber>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include "utils/Logger.h"
#include "utils/ReplyLog.h"
#include "app/version.h"


namespace {

// /tmp 是多用户共享的：固定文件名可被别的用户预先放个符号链接，所以用独占创建的随机文件名，仅属主可读写执行
bool writeUpdaterScript(const QString& script, QString* path)
{
    QTemporaryFile f(QDir::tempPath() + "/voice_ime_updater_XXXXXX.sh");
    f.setAutoRemove(false);
    if (!f.open()) return false;
    f.write(script.toUtf8());
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    *path = f.fileName();
    return true;
}

}

UpdateManager::UpdateManager(QNetworkAccessManager* networkManager, QObject* parent)
    : QObject(parent), m_networkManager(networkManager) {
    setProjectInfo("Zeuear", "IME_Audio", PROJECT_VERSION);
}

void UpdateManager::setProjectInfo(const QString& owner, const QString& repo, const QString& currentVersion) {
    m_owner = owner;
    m_repo = repo;
    m_currentVersion = currentVersion;
}

QString UpdateManager::defaultDownloadPath() {
    QString ext;
#if defined(Q_OS_WIN)
    ext = ".exe";
#elif defined(Q_OS_MAC)
    ext = ".dmg";
#elif defined(Q_OS_LINUX)
    ext = ".AppImage";
#endif
    return QDir::tempPath() + "/VoiceIME_new_version" + ext;
}

bool UpdateManager::isNewer(const QString& latest, const QString& current) {
    auto stripV = [](QString v) {
        if (v.startsWith('v', Qt::CaseInsensitive)) v.remove(0, 1);
        return v;
    };
    const QVersionNumber latestNum = QVersionNumber::fromString(stripV(latest));
    const QVersionNumber currentNum = QVersionNumber::fromString(stripV(current));
    if (latestNum.isNull() || currentNum.isNull()) {
        LOG_DEBUG("Could not parse version numbers, falling back to string compare.");
        return latest > current;
    }
    return latestNum > currentNum;
}

void UpdateManager::checkForUpdates() {
    if (m_owner.isEmpty() || m_repo.isEmpty()) {
        LOG_ERROR("Update check failed: project info not set");
        emit updateError("Project info not set.");
        return;
    }

    m_downloadUrl.clear();
    m_releaseNotes.clear();

    QString url = QString("https://api.github.com/repos/%1/%2/releases/latest").arg(m_owner, m_repo);
    QNetworkRequest request((QUrl(url)));
    request.setHeader(QNetworkRequest::UserAgentHeader, "VoiceIME-Updater-Client");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply* reply = m_networkManager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onVersionCheckFinished(reply);
    });
}

void UpdateManager::onVersionCheckFinished(QNetworkReply* reply) {
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        LOG_ERROR(QString("Update check failed: %1").arg(replyLogText(reply)));
        emit updateError(reply->errorString());
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    QJsonObject obj = doc.object();

    if (obj.isEmpty()) {
        LOG_ERROR("Update check failed: invalid response from GitHub");
        emit updateError("Invalid response from GitHub.");
        return;
    }

    QString latestVersion = obj.value("tag_name").toString().trimmed();
    if (latestVersion.isEmpty()) {
        LOG_ERROR("Update check failed: release response missing tag_name");
        emit updateError("Release response missing tag_name.");
        return;
    }

    if (!isNewer(latestVersion, m_currentVersion)) {
        LOG_INFO("Already on the latest version");
        emit upToDate(m_currentVersion);
        return;
    }

    QJsonArray assets = obj.value("assets").toArray();
    QString expectedSuffix;
#if defined(Q_OS_WIN)
    expectedSuffix = ".exe";
#elif defined(Q_OS_MAC)
    expectedSuffix = ".dmg";
#elif defined(Q_OS_LINUX)
    expectedSuffix = ".AppImage";
#endif

    // macOS 同版本有 arm64 与 x86_64 两个 dmg，必须按本机架构挑，否则 Intel 机器下到 arm64 包无法运行
    QString expectedArch;
#if defined(Q_OS_MAC)
    expectedArch = QSysInfo::buildCpuArchitecture();
#endif

    QString downloadUrl;
    for (int i = 0; i < assets.size(); ++i) {
        QString assetName = assets[i].toObject().value("name").toString();
        if (expectedSuffix.isEmpty() || !assetName.endsWith(expectedSuffix, Qt::CaseInsensitive)) {
            continue;
        }
        if (!expectedArch.isEmpty() && !assetName.contains(expectedArch, Qt::CaseInsensitive)) {
            continue;
        }
        downloadUrl = assets[i].toObject().value("browser_download_url").toString();
        m_assetDigest = assets[i].toObject().value("digest").toString();
        break;
    }

    if (downloadUrl.isEmpty()) {
        LOG_ERROR("Update check failed: no executable asset in the latest release");
        emit updateError(tr("Could not find an executable asset in the latest release."));
        return;
    }

    m_downloadUrl = downloadUrl;
    m_releaseNotes = obj.value("body").toString();
    emit updateAvailable(latestVersion, m_downloadUrl, m_releaseNotes);
}

void UpdateManager::downloadUpdate(const QString& savePath) {
    if (m_downloadUrl.isEmpty()) {
        LOG_ERROR("Update download failed: no download URL");
        emit updateError(tr("No download URL available. Call checkForUpdates() first."));
        return;
    }

    if (!m_downloader) {
        m_downloader = new Downloader(m_networkManager, this);
        m_downloader->setUserAgent("VoiceIME-Updater-Client");
        connect(m_downloader, &Downloader::progress, this,
                [this](const QString&, qint64 received, qint64 total, double) { emit downloadProgress(received, total); });
        connect(m_downloader, &Downloader::finished, this, &UpdateManager::downloadFinished);
        connect(m_downloader, &Downloader::error, this, &UpdateManager::updateError);
    }
    m_downloader->setVerifier([digest = m_assetDigest](const QString& partPath) { return verifyDigest(partPath, digest); });
    m_downloader->start(QUrl(m_downloadUrl), savePath);
}

QString UpdateManager::verifyDigest(const QString& filePath, const QString& digest) {
    const QString prefix = QStringLiteral("sha256:");
    if (!digest.startsWith(prefix, Qt::CaseInsensitive)) return {};
    QFile file(filePath);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file)) return QStringLiteral("无法读取下载的更新包");
    if (QString::fromLatin1(hash.result().toHex()).compare(digest.mid(prefix.size()), Qt::CaseInsensitive) != 0)
        return QStringLiteral("更新包校验失败，已丢弃，请重新下载");
    return {};
}

bool UpdateManager::launchUpdaterAndPrepareExit(const QString& downloadedFilePath, QString* errorMessage) {
    if (!QFile::exists(downloadedFilePath)) {
        if (errorMessage) *errorMessage = "Downloaded update file not found.";
        return false;
    }
#if defined(Q_OS_WIN)
    return launchUpdaterWindows(downloadedFilePath, errorMessage);
#elif defined(Q_OS_MAC)
    return launchUpdaterMacOS(downloadedFilePath, errorMessage);
#elif defined(Q_OS_LINUX)
    return launchUpdaterLinux(downloadedFilePath, errorMessage);
#else
    if (errorMessage) *errorMessage = "Auto-update not supported on this platform.";
    return false;
#endif
}

bool UpdateManager::launchUpdaterLinux(const QString& downloadedFilePath, QString* errorMessage) {
    const qint64 pid = QCoreApplication::applicationPid();
    const QString targetPath = QCoreApplication::applicationFilePath();

    QString script = QString(
        "#!/bin/bash\n"
        "while kill -0 %1 2>/dev/null; do sleep 0.5; done\n"
        "mv -f \"%2\" \"%3\"\n"
        "chmod +x \"%3\"\n"
        "\"%3\" &\n"
        "rm -- \"$0\"\n"
    ).arg(pid).arg(downloadedFilePath, targetPath);

    QString scriptPath;
    if (!writeUpdaterScript(script, &scriptPath)) {
        if (errorMessage) *errorMessage = "Could not create updater script.";
        return false;
    }

    return QProcess::startDetached("/bin/bash", { scriptPath });
}

QString UpdateManager::macUpdaterScript(qint64 pid, const QString& dmgPath, const QString& targetApp) {
    // 脚本在本程序退出后才跑，没有任何界面可以报错；过去失败时一声不吭，最后 open 的是没被换掉的旧版本，
    // 用户看到的就是「更新完还是旧版」。所以：全程写日志、先改名再换（失败能原样放回，不会留下半个 .app）、
    // 自动替换不成就把 dmg 打开让用户手动拖进「应用程序」。
    // 失败时不启动旧版：它会再次提示更新、再次失败
    return QString(R"SH(#!/bin/bash
LOG="$HOME/Library/Logs/ImeAudio_update.log"
mkdir -p "$HOME/Library/Logs"
exec >>"$LOG" 2>&1
echo "=== update $(date) ==="
DMG="%2"
TARGET="%3"
WAITED=0
while kill -0 %1 2>/dev/null; do
    if [ "$WAITED" -ge 120 ]; then
        echo "update FAILED, app did not exit in 60s"
        osascript -e 'display notification "ImeAudio 没有正常退出，请强制退出后把它拖进「应用程序」文件夹覆盖旧版本" with title "ImeAudio"'
        open "$DMG"
        rm -- "$0"
        exit 1
    fi
    sleep 0.5
    WAITED=$((WAITED + 1))
done
NEW="$TARGET.new"
OLD="$TARGET.old"
MOUNT=$(mktemp -d /tmp/voice_ime_update.XXXXXX)
OK=0
rm -rf "$NEW" "$OLD"
if hdiutil attach "$DMG" -nobrowse -readonly -noautoopen -mountpoint "$MOUNT" >/dev/null; then
    SRC=$(find "$MOUNT" -maxdepth 1 -name '*.app' -print -quit)
    echo "source: $SRC"
    if [ -n "$SRC" ] && ditto "$SRC" "$NEW"; then
        if mv "$TARGET" "$OLD"; then
            if mv "$NEW" "$TARGET"; then
                OK=1
            else
                echo "move new app into place failed, restoring old one"
                mv "$OLD" "$TARGET"
            fi
        else
            echo "move old app aside failed (permission or App Management protection?)"
        fi
    else
        echo "copy app out of dmg failed"
    fi
    hdiutil detach "$MOUNT" -quiet || hdiutil detach "$MOUNT" -force -quiet
else
    echo "hdiutil attach failed"
fi
rm -rf "$NEW"
rmdir "$MOUNT" 2>/dev/null
if [ "$OK" = 1 ]; then
    echo "update ok"
    rm -rf "$OLD"
    rm -f "$DMG"
    open "$TARGET"
else
    echo "update FAILED, opening dmg for manual install"
    osascript -e 'display notification "自动更新没有成功，请把 ImeAudio 拖进「应用程序」文件夹覆盖旧版本" with title "ImeAudio"'
    open "$DMG"
fi
rm -- "$0"
)SH").arg(pid).arg(dmgPath, targetApp);
}

bool UpdateManager::launchUpdaterMacOS(const QString& downloadedFilePath, QString* errorMessage) {
    const QString targetApp = QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../../..");
    const QString script = macUpdaterScript(QCoreApplication::applicationPid(), downloadedFilePath, targetApp);

    QString scriptPath;
    if (!writeUpdaterScript(script, &scriptPath)) {
        if (errorMessage) *errorMessage = "Could not create updater script.";
        return false;
    }

    return QProcess::startDetached("/bin/bash", { scriptPath });
}

bool UpdateManager::launchUpdaterWindows(const QString& downloadedFilePath, QString* errorMessage) {
    if (!QFile::exists(downloadedFilePath)) {
        if (errorMessage) *errorMessage = "Downloaded update file not found.";
        return false;
    }

    const QString currentExeName = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
    const QString targetExePath = QFileInfo(QCoreApplication::applicationFilePath()).absoluteFilePath();

    QString batchContent = QString(
        "@echo off\n"
        "setlocal enabledelayedexpansion\n"
        "chcp 65001 > nul\n"
        "echo [Updater] Waiting for application to exit...\n"
        ":loop\n"
        "tasklist /fi \"imagename eq %1\" | find /i \"%1\" > nul\n"
        "if not errorlevel 1 (\n"
        "    timeout /t 1 > nul\n"
        "    goto loop\n"
        ")\n"
        "echo [Updater] Application closed. Running installer silently...\n"
        "\"%2\" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOCANCEL /SP-\n"
        "if !errorlevel! neq 0 (\n"
        "    echo [Updater] Installer exited with code !errorlevel!, opening it for manual setup.\n"
        "    start \"\" \"%2\"\n"
        "    goto end\n"
        ")\n"
        "echo [Updater] Update done. Restarting...\n"
        "start \"\" \"%3\"\n"
        "del \"%2\" > nul 2>&1\n"
        ":end\n"
        "(goto) 2>nul & del \"%~f0\"\n"
    ).arg(currentExeName, QDir::toNativeSeparators(downloadedFilePath), targetExePath);

    const QString batchPath = QDir::tempPath() + "/voice_ime_updater.bat";
    QFile batchFile(batchPath);
    if (!batchFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage) *errorMessage = "Could not create updater script.";
        return false;
    }   
    batchFile.write(batchContent.toUtf8());
    batchFile.close();

    qDebug() << "Launching updater script:" << batchPath;
    bool success = QProcess::startDetached("cmd.exe", { "/c", "start", "/min", "", QDir::toNativeSeparators(batchPath) });
    if (!success) {
        if (errorMessage) *errorMessage = "Failed to launch the updater script.";
        return false;
    }

    return true;
}