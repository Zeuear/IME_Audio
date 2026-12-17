#include "EouModelManager.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "utils/AppPaths.h"
#include "utils/Downloader.h"
#include "utils/Logger.h"

namespace {

// 固定到提交，仓库后续更新不会让已发布的版本拿到对不上哈希的文件
constexpr char kBaseUrl[] =
    "https://huggingface.co/Sporer/imeaudio-eou-multilingual/resolve/17deaad0a4f409fedf111693ef18729b9b8290ba/";
constexpr int kStallTimeoutMs = 30000;

struct ModelFile {
    const char* name;
    qint64 size;
    const char* sha256;
};

constexpr ModelFile kFiles[] = {
    { "vocab.tsv", 6245650, "b0bfc9e9640ffeb3581cbe9aca6cc6093a6f1e08e01e0e7b6891a7a33b1e0e99" },
    { "model.onnx", 112163507, "401a54ad72a9528b021c88603e4d1bfa285c536cdcdfead6253b17c634704748" },
};

// 多语言模型训练覆盖的语言，新增语言或模型时扩充这里
constexpr const char* kLanguages[] = { "zh", "en", "hi", "ne" };

QString filePath(const ModelFile& f)
{
    return QDir(AppPaths::eouModelDir()).absoluteFilePath(QString::fromLatin1(f.name));
}

bool fileReady(const ModelFile& f)
{
    // 只有校验通过才会改成正式名，大小对得上即可
    return QFileInfo(filePath(f)).size() == f.size;
}

QString sha256OfFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)) return {};
    return QString::fromLatin1(hash.result().toHex());
}

}

EouModelManager::EouModelManager(QNetworkAccessManager* nam, QObject* parent)
    : QObject(parent), m_nam(nam)
{
}

bool EouModelManager::supports(const QString& languageCode)
{
    for (const char* code : kLanguages)
        if (languageCode == QLatin1String(code)) return true;
    return false;
}

bool EouModelManager::isReady()
{
    for (const ModelFile& f : kFiles)
        if (!fileReady(f)) return false;
    return true;
}

void EouModelManager::ensure(const QString& languageCode)
{
    if (!supports(languageCode)) return;
    if (isReady()) {
        emit ready();
        return;
    }
    if (m_downloader) return;
    QDir().mkpath(AppPaths::eouModelDir());
    downloadNext();
}

void EouModelManager::downloadNext()
{
    const ModelFile* next = nullptr;
    for (const ModelFile& f : kFiles) {
        if (!fileReady(f)) {
            next = &f;
            break;
        }
    }
    if (!next) {
        LOG_INFO("EouModelManager: model downloaded");
        emit ready();
        return;
    }

    auto* dl = new Downloader(m_nam, this);
    m_downloader = dl;
    dl->setUserAgent("ImeAudio");
    dl->setStallTimeoutMs(kStallTimeoutMs);
    const QString sha = QString::fromLatin1(next->sha256);
    dl->setVerifier([sha](const QString& partPath) {
        return sha256OfFile(partPath) == sha ? QString() : QStringLiteral("断句模型校验失败");
    });
    connect(dl, &Downloader::finished, this, [this, dl]() {
        dl->deleteLater();
        m_downloader = nullptr;
        downloadNext();
    });
    connect(dl, &Downloader::error, this, [this, dl](const QString& err) {
        dl->deleteLater();
        m_downloader = nullptr;
        // 后台功能，失败不打扰用户，下次启动或切换语言再试
        LOG_WARN(QString("EouModelManager: download failed: %1").arg(err));
    });
    dl->start(QUrl(QString::fromLatin1(kBaseUrl) + QString::fromLatin1(next->name)), filePath(*next));
}
