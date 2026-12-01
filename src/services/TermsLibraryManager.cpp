#include "TermsLibraryManager.h"
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QSet>
#include <QMap>
#include <algorithm>
#include <functional>
#include <QCoreApplication>
#include "utils/AppPaths.h"
TermsLibraryManager::TermsLibraryManager(QObject *parent) : TermsLibraryManager(defaultPath(), parent) {}

TermsLibraryManager::TermsLibraryManager(const QString &path, QObject *parent) : QObject(parent), m_path(path) {
    connect(this, &TermsLibraryManager::termsReloaded, this, [this]() {
        saveToTsv(m_path);
    });

    loadFromTsv(m_path);
}

QString TermsLibraryManager::defaultPath() {
    return AppPaths::termsFile();
}

namespace {
TermItem itemFromColumns(const QStringList& cols) {
    TermItem item;
    item.enabled = (cols.value(0) == "1");
    item.wrong = cols.value(1);
    item.correct = cols.value(2);
    item.aliases = cols.value(3);
    item.mode = cols.value(4).isEmpty() ? "all" : cols.value(4);
    item.tags = cols.value(5);
    item.notes = cols.value(6);
    return item;
}
}

bool TermsLibraryManager::loadFromTsv(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    m_items.clear();
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    while (!in.atEnd()) {
        QStringList cols = in.readLine().split('\t');
        if (cols.size() < 2) continue;
        m_items.append(itemFromColumns(cols));
    }
    file.close();   // termsReloaded 会存回同一个文件，Windows 上开着就替换不了
    emit termsReloaded();
    return true;
}

bool TermsLibraryManager::saveToTsv(const QString &path) const {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    for (const auto &item : m_items) {
        out << (item.enabled ? "1" : "0") << '\t'
            << item.wrong << '\t' << item.correct << '\t'
            << item.aliases << '\t' << item.mode << '\t'
            << item.tags << '\t' << item.notes << '\n';
    }
    out.flush();
    return file.commit();
}

bool TermsLibraryManager::readImportFile(const QString &path, QVector<TermItem> *out) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    out->clear();
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    while (!in.atEnd()) {
        const QStringList cols = in.readLine().split('\t');
        if (cols.size() < 3 || (cols[0] != "0" && cols[0] != "1")) continue;
        out->append(itemFromColumns(cols));
    }
    return true;
}

void TermsLibraryManager::replaceItems(const QVector<TermItem>& items) {
    m_items = items;
    emit termsReloaded();
}

int TermsLibraryManager::mergeItems(const QVector<TermItem>& items) {
    const auto keyOf = [](const TermItem& i) { return i.wrong + '\t' + i.correct + '\t' + i.aliases; };
    QSet<QString> seen;
    for (const TermItem& i : std::as_const(m_items)) seen.insert(keyOf(i));
    QVector<TermItem> added;
    for (const TermItem& i : items) {
        if (seen.contains(keyOf(i))) continue;
        seen.insert(keyOf(i));
        added.append(i);
    }
    addItems(added);
    return added.size();
}

bool TermsLibraryManager::importFromFile(const QString &path) { return loadFromTsv(path); }
bool TermsLibraryManager::exportToFile(const QString &path) const { return saveToTsv(path); }

QStringList TermsLibraryManager::checkConflicts() const {
    QStringList conflicts;
    QMap<QString, int> heardMap;
    for (int i = 0; i < m_items.size(); ++i) {
        const auto& item = m_items[i];
        if (!item.enabled) continue;

        for (const QString& w : item.heard()) {
            if (w == item.correct) {
                conflicts << QString("无效替换(相同): %1").arg(w);
                continue;
            }
            if (heardMap.contains(w)) {
                const QString& other = m_items[heardMap[w]].correct;
                if (other != item.correct) {
                    conflicts << QString("映射冲突: [%1] 分别指向 [%2] 和 [%3]").arg(w, other, item.correct);
                }
            } else {
                heardMap.insert(w, i);
            }
        }

        // 写成又是别的词条的听成：A->B, B->C 会链式替换，A->B, B->A 互相抵消
        for (int j = 0; j < m_items.size(); ++j) {
            if (i == j || !m_items[j].enabled || !m_items[j].heard().contains(item.correct)) continue;
            if (item.heard().contains(m_items[j].correct)) {
                if (i < j) {
                    conflicts << QString("循环引用: [%1] <-> [%2]").arg(item.correct, m_items[j].correct);
                }
            } else {
                conflicts << QString("链式依赖: [%1]->[%2]").arg(item.correct, m_items[j].correct);
            }
        }
    }
    return conflicts;
}

void TermsLibraryManager::updateItem(int index, const TermItem& newItem) {
    if (index >= 0 && index < m_items.size()) {
        m_items[index] = newItem;
        emit termsReloaded(); 
    }
}

void TermsLibraryManager::addItem(const TermItem& item) {
    m_items.append(item);
    emit termsReloaded();
}

void TermsLibraryManager::addItems(const QVector<TermItem>& items) {
    if (items.isEmpty()) return;
    m_items += items;
    emit termsReloaded();
}

void TermsLibraryManager::removeItem(int index) {
    if (index >= 0 && index < m_items.size()) {
        m_items.removeAt(index);
        emit termsReloaded();
    }
}

void TermsLibraryManager::setEnabled(const QList<int>& rows, bool enabled) {
    for (int row : rows) {
        if (row >= 0 && row < m_items.size()) m_items[row].enabled = enabled;
    }
    emit termsReloaded();
}

void TermsLibraryManager::removeItems(QList<int> rows) {
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int row : rows) {
        if (row >= 0 && row < m_items.size()) m_items.removeAt(row);
    }
    emit termsReloaded();
}

void TermsLibraryManager::clear() {
    m_items.clear();
    emit termsReloaded();
}

QString TermsLibraryManager::duplicateHeard(const QStringList& words, int excludeRow) const {
    for (int i = 0; i < m_items.size(); ++i) {
        if (i == excludeRow || !m_items[i].enabled) continue;
        const QStringList existing = m_items[i].heard();
        for (const QString& w : words) {
            if (existing.contains(w, Qt::CaseInsensitive)) return w;
        }
    }
    return {};
}

namespace {
bool sameWord(QChar a, QChar b) {
    const auto isLatin = [](QChar c) { return c.isLetter() && c.script() == QChar::Script_Latin; };
    return (isLatin(a) && isLatin(b)) || (a.isDigit() && b.isDigit());
}

// "ai" 不能改到 "wait" 里面；字母与数字之间算词界（gpt4），中日韩文字没有词界
bool atWordBoundary(const QString& text, qsizetype pos, const QString& word) {
    const qsizetype end = pos + word.size();
    if (pos > 0 && sameWord(text[pos - 1], word.front())) return false;
    return end >= text.size() || !sameWord(word.back(), text[end]);
}
}

QString TermsLibraryManager::applyReplaceRules(const QString& text, const QString& rules) {
    if (rules.isEmpty()) return text;

    QVector<QPair<QString, QString>> ruleList;
    const auto pairs = rules.split(';', Qt::SkipEmptyParts);
    for (const QString& pair : pairs) {
        QStringList kv = pair.split("=>");
        if (kv.size() != 2 || kv[0].isEmpty()) continue;
        ruleList.append({ kv[0], kv[1] });
    }
    if (ruleList.isEmpty()) return text;

    // 按 wrong 长度降序排列：优先匹配更长的词，避免短词提前吃掉长词的一部分
    std::sort(ruleList.begin(), ruleList.end(), [](const auto& a, const auto& b) {
        return a.first.length() > b.first.length();
        });

    QString result = text;
    QMap<QString, QString> placeholderMap;
    int placeholderIndex = 0;

    for (const auto& rule : ruleList) {
        // 占位符用私用区单字符：带数字的占位符会被后面的数字规则匹配到
        const QString placeholder(QChar(static_cast<char16_t>(0xE000 + placeholderIndex)));
        bool used = false;
        for (qsizetype pos = result.indexOf(rule.first); pos >= 0; pos = result.indexOf(rule.first, pos)) {
            if (!atWordBoundary(result, pos, rule.first)) {
                ++pos;
                continue;
            }
            result.replace(pos, rule.first.size(), placeholder);
            placeholderMap.insert(placeholder, rule.second);
            used = true;
            pos += placeholder.size();
        }
        // 只有命中才占号：私用区只有 6400 个，词典可能更大
        if (used) ++placeholderIndex;
    }

    for (auto it = placeholderMap.constBegin(); it != placeholderMap.constEnd(); ++it) {
        result.replace(it.key(), it.value());
    }

    return result;
}

// 分隔符在括号里不算：词典里常有「触犯（诫命、条例）」这样括号内带顿号的整词。
// 只有括号能闭合才算括号，没闭合的左括号不会吞掉后面的内容
QStringList TermsLibraryManager::splitWords(const QString& text) {
    static const QString kSeparators = QStringLiteral(",，、;；/");
    static const QString kOpen = QStringLiteral("(（[【");
    static const QString kClose = QStringLiteral(")）]】");

    QStringList list;
    QString current;
    QList<QChar> expect;   // 正在等待的右括号
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        const int open = kOpen.indexOf(c);
        if (open >= 0 && text.indexOf(kClose[open], i + 1) >= 0) {
            expect.append(kClose[open]);
        } else if (!expect.isEmpty() && c == expect.last()) {
            expect.removeLast();
        } else if (expect.isEmpty() && kSeparators.contains(c)) {
            list << current.trimmed();
            current.clear();
            continue;
        }
        current += c;
    }
    list << current.trimmed();
    list.removeAll(QString());
    return list;
}

QStringList TermItem::heard() const {
    QStringList words;
    if (!wrong.trimmed().isEmpty()) words << wrong.trimmed();
    words << TermsLibraryManager::splitWords(aliases);
    return words;
}

void TermItem::setHeard(const QStringList& words) {
    wrong = words.value(0);
    aliases = words.mid(1).join(", ");
}

TermsLibraryManager::TermsRuleSet TermsLibraryManager::buildAllRules() const {
    TermsRuleSet result;
    QStringList replaceRules, aiRules;
    QSet<QString> hotwordSeen;
    // 有"听成了什么"的词条是确实被听错过的，价值最高，排在前面；热词名额有限（见 HotwordPrompt）时先保它们
    QList<HotwordSelector::Entry> withHeard, withoutHeard;

    for (const auto& item : m_items) {
        if (!item.enabled) continue;
        const QString correct = item.correct.trimmed();
        if (correct.isEmpty()) continue;

        result.enabledCount++;
        const QStringList heard = item.heard();

        for (const QString& w : heard) {
            if (w != correct) replaceRules << QString("%1=>%2").arg(w, correct);
        }
        if (!heard.isEmpty()) result.replaceCount++;

        aiRules << (heard.isEmpty() ? correct : QString("%1=%2").arg(heard.join('/'), correct));
        result.aiCount++;

        // 热词只放正确写法：放进听错的词等于让识别器更倾向于识别出错词
        if (!hotwordSeen.contains(correct)) {
            hotwordSeen.insert(correct);
            (heard.isEmpty() ? withoutHeard : withHeard).push_back({ correct, heard });
            result.hotwordCount++;
        }
    }

    result.hotwordEntries = withHeard + withoutHeard;
    for (const auto& e : result.hotwordEntries) result.hotwords << e.text;

    result.replaceRules = replaceRules.join(';');
    result.aiVocab = aiRules.join(';');
    return result;
}
