#include "ModelLicenses.h"
#include "utils/Logger.h"
#include <QFile>
#include <QJsonDocument>

const QJsonObject& ModelLicenses::models()
{
    static const QJsonObject all = [] {
        QFile f(QStringLiteral(":/model_licenses.json"));
        if (!f.open(QIODevice::ReadOnly)) {
            LOG_WARN("Model license data not found in resources");
            return QJsonObject{};
        }
        return parseModels(f.readAll());
    }();
    return all;
}

QJsonObject ModelLicenses::parseModels(const QByteArray& json)
{
    return QJsonDocument::fromJson(json).object().value(QStringLiteral("models")).toObject();
}

ModelLicenses::Entry ModelLicenses::find(const QJsonObject& models, const QString& repoId)
{
    const QJsonObject o = models.value(repoId).toObject();
    Entry e;
    e.license = o.value(QStringLiteral("license")).toString();
    e.attribution = o.value(QStringLiteral("attribution")).toString();
    // 只认明确的 yes / no；缺字段、拼错、空串都不能被当成可商用
    const QString c = o.value(QStringLiteral("commercial")).toString();
    if (c == QLatin1String("yes")) e.commercial = Commercial::Yes;
    else if (c == QLatin1String("no")) e.commercial = Commercial::No;
    if (e.commercial == Commercial::Unverified) e = Entry{};
    return e;
}

ModelLicenses::Entry ModelLicenses::find(const QString& repoId)
{
    return find(models(), repoId);
}
