#pragma once
#include <QMetaEnum>
#include <QNetworkReply>
#include <QString>

// @brief 写日志用的网络错误描述：errorString() 会随界面/系统语言变成中文，这里只用状态码和枚举名
inline QString replyLogText(const QNetworkReply* reply)
{
    return QStringLiteral("HTTP %1, %2")
        .arg(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt())
        .arg(QString::fromLatin1(QMetaEnum::fromType<QNetworkReply::NetworkError>().valueToKey(reply->error())));
}
