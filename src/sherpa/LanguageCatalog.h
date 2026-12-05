#pragma once

#include <QString>
#include <QStringList>

// @brief
// 语种显示名
class LanguageCatalog {
public:
    static QString codeOf(const QString& key);
    static QString keyOfCode(const QString& code);         
    static QString displayName(const QString& key);
    static QString plainName(const QString& key);     
    // 全部语种的英文 key（与 codeOf / keyOfCode 同一张表）
    static QStringList allKeys();
    // 简体中文名，与界面当前语言无关；词典文件里写的是中文语种名（如「尼泊尔语」），
    // 界面切成英文时 plainName 返回英文名，匹配不上，所以另取一份固定的中文
    static QString chineseName(const QString& key);
};
