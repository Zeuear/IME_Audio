    #pragma once
    #include <QObject>
    #include <QString>
    #include <QVector>
    #include "hotword/HotwordSelector.h"

    // 一条词条 = "听成"（可多个）→ "写成"。听成留空表示只提示识别器有这个词。
    // wrong / aliases 分两列只是为了兼容 terms.tsv：第一个听成写进 wrong，其余写进 aliases。
    // mode 已不再区分，每条词条都同时用于替换、AI 词库和热词，读写时保留以兼容旧文件。
    struct TermItem {
        bool enabled = true;
        QString wrong;
        QString correct;
        QString aliases;
        QString mode = "all";
        QString tags;
        QString notes;

        QStringList heard() const;
        void setHeard(const QStringList& words);
    };

    class TermsLibraryManager : public QObject {
        Q_OBJECT
    public:
        explicit TermsLibraryManager(QObject *parent = nullptr);
        explicit TermsLibraryManager(const QString &path, QObject *parent = nullptr);

        bool loadFromTsv(const QString &path);
        bool saveToTsv(const QString &path) const;

        bool importFromFile(const QString &path);
        // 只解析，不动词库；跳过不是「0/1 听成 正确写法 …」的行
        static bool readImportFile(const QString &path, QVector<TermItem> *out);
        void replaceItems(const QVector<TermItem>& items);
        // 返回追加条数
        int mergeItems(const QVector<TermItem>& items);
        bool exportToFile(const QString &path) const;

        QStringList checkConflicts() const;

        QVector<TermItem> &items() { return m_items; }
        const QVector<TermItem> &items() const { return m_items; }

        void updateItem(int index, const TermItem& newItem);
        void addItem(const TermItem& item);
        // 批量导入用：整批追加后只保存一次、只重建一次规则
        void addItems(const QVector<TermItem>& items);
        void removeItem(int index);
        // 批量操作只发一次 termsReloaded，避免每条都重建规则、写一次文件
        void setEnabled(const QList<int>& rows, bool enabled);
        void removeItems(QList<int> rows);
        void clear();

        static QString defaultPath();
        QString path() const { return m_path; }

        QString duplicateHeard(const QStringList& words, int excludeRow = -1) const;
        static QString applyReplaceRules(const QString& text, const QString& rules);

        static QStringList splitWords(const QString& text);

        struct TermsRuleSet {
            QString replaceRules;
            QString aiVocab;
            QStringList hotwords;
            QList<HotwordSelector::Entry> hotwordEntries;
            int enabledCount = 0;
            int replaceCount = 0;
            int aiCount = 0;
            int hotwordCount = 0;
        };
        TermsRuleSet buildAllRules() const;

    signals:
        void termsReloaded();

    private:
        QString m_path;
        QVector<TermItem> m_items;
    };