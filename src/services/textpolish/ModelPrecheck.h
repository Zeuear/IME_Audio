#pragma once
#include <QString>
#include <QStringList>

// @brief 开始转录前对翻译模型的预检结果。纯逻辑，便于单测。
// Missing 只在"列表确实拿到了，而模型不在里面"时成立：
// 服务没启动、超时、认证失败都拿不到列表，这时不能断定模型不存在，只能返回 Unknown，
// 让翻译请求自己报出真正的错误，不能把一次暂时的连接失败当成模型失效。
enum class ModelCheck { Ok, Missing, Unknown };

inline ModelCheck classifyModel(bool listFetched, const QStringList& models, const QString& model) {
    const QString wanted = model.trimmed();
    // 没填模型名由翻译请求本身提示"请选择模型"；空列表无法证明什么
    if (wanted.isEmpty() || !listFetched || models.isEmpty()) return ModelCheck::Unknown;
    return models.contains(wanted) ? ModelCheck::Ok : ModelCheck::Missing;
}

inline QString missingModelMessage(const QString& model) {
    return QStringLiteral("模型 “%1” 不在 Open WebUI 当前的模型列表中，请到设置页重新选择模型").arg(model.trimmed());
}
