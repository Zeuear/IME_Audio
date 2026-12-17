#pragma once
#include <QObject>
#include <QString>

class Downloader;
class QNetworkAccessManager;

// @brief
// 断句模型按识别语言按需下载：切到支持的语言才从 HuggingFace 拉取，不随安装包分发。
// 每个文件用固定的 SHA-256 校验，不符就丢弃。
class EouModelManager : public QObject {
    Q_OBJECT
public:
    explicit EouModelManager(QNetworkAccessManager* nam, QObject* parent = nullptr);

    static bool supports(const QString& languageCode);
    static bool isReady();

    // 语言不支持时什么也不做；已就绪直接发 ready
    void ensure(const QString& languageCode);

signals:
    void ready();

private:
    void downloadNext();

    QNetworkAccessManager* m_nam = nullptr;
    Downloader* m_downloader = nullptr;
};
