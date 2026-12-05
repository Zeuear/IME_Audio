#pragma once
#include <QJsonObject>
#include <QString>

// @brief 模型许可登记表（resources/model_licenses.json）：关于页按它把模型分成「可商用 / 仅限非商用 / 未核实」。
// 没有登记的模型一律是「未核实」，绝不默认当成可商用。
class ModelLicenses {
public:
    enum class Commercial { Yes, No, Unverified };

    struct Entry {
        Commercial commercial = Commercial::Unverified;
        QString license;       // 许可名称；未核实时为空
        QString attribution;   // 署名要求类别：notice / credit / indic / nvidia，界面再翻成文字
    };

    static const QJsonObject& models();
    static QJsonObject parseModels(const QByteArray& json);

    static Entry find(const QJsonObject& models, const QString& repoId);
    static Entry find(const QString& repoId);
};
