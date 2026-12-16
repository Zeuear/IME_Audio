#include "EouTokenizer.h"

#include <QFile>
#include <QTextStream>
#include <algorithm>
#include <limits>

#include "utils/Logger.h"

namespace {
// 与 tokenizers 的 Unigram 一致：未知字符按最低分再减 10
constexpr double kUnkPenalty = 10.0;
const char32_t kMeta = U'▁';
constexpr int kLatticeUnk = -1;   // 切分时找不到任何 piece 的字符

bool hasCjkOrDevanagari(const QString& s)
{
    for (const QChar c : s) {
        const ushort u = c.unicode();
        if ((u >= 0x4E00 && u <= 0x9FFF) || (u >= 0x0900 && u <= 0x097F)) return true;
    }
    return false;
}
}

bool EouTokenizer::load(const QString& vocabPath)
{
    QFile file(vocabPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG_WARN(QString("EouTokenizer: cannot open %1").arg(vocabPath));
        return false;
    }
    m_pieces.clear();
    m_maxPieceLen = 0;
    m_minScore = 0.0;
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    int index = 0;
    while (!in.atEnd()) {
        const QString line = in.readLine();
        const QStringList cols = line.split('\t');
        if (cols.size() != 3) {
            LOG_WARN(QString("EouTokenizer: bad line %1 in %2").arg(index + 1).arg(vocabPath));
            m_pieces.clear();
            return false;
        }
        // 前 4 个是 <s> <pad> </s> <unk>，不参与切分
        if (index++ >= 4) addPiece(cols[0], cols[1].toDouble(), cols[2].toInt());
    }
    LOG_INFO(QString("EouTokenizer: %1 pieces loaded").arg(m_pieces.size()));
    return !m_pieces.isEmpty();
}

void EouTokenizer::addPiece(const QString& piece, double score, int id)
{
    m_pieces.insert(piece, { score, id });
    m_maxPieceLen = std::max(m_maxPieceLen, int(piece.toUcs4().size()));
    m_minScore = std::min(m_minScore, score);
}

QString EouTokenizer::normalize(const QString& text)
{
    const QString nfkc = text.normalized(QString::NormalizationForm_KC);
    QString out;
    out.reserve(nfkc.size());
    for (const QChar c : nfkc) {
        switch (c.category()) {
        case QChar::Punctuation_Connector:
        case QChar::Punctuation_Dash:
        case QChar::Punctuation_Open:
        case QChar::Punctuation_Close:
        case QChar::Punctuation_InitialQuote:
        case QChar::Punctuation_FinalQuote:
        case QChar::Punctuation_Other:
            break;
        default:
            out += c;
        }
    }
    out = out.simplified();
    return hasCjkOrDevanagari(out) ? out : out.toLower();
}

void EouTokenizer::encodeWord(const std::u32string& word, std::vector<int64_t>& out) const
{
    const int n = int(word.size());
    const double unkScore = m_minScore - kUnkPenalty;
    std::vector<double> best(n + 1, -std::numeric_limits<double>::infinity());
    std::vector<int> from(n + 1, -1), ids(n + 1, kLatticeUnk);
    best[0] = 0.0;
    // 起点从左到右、长度从短到长，只有更高分才替换：同分时与 tokenizers 选同一条路径
    for (int start = 0; start < n; ++start) {
        bool hasSingle = false;
        const int maxLen = std::min(m_maxPieceLen, n - start);
        for (int len = 1; len <= maxLen; ++len) {
            const auto it = m_pieces.constFind(QString::fromUcs4(word.data() + start, len));
            if (it == m_pieces.constEnd()) continue;
            if (len == 1) hasSingle = true;
            const double score = best[start] + it->score;
            const int end = start + len;
            if (from[end] < 0 || score > best[end]) {
                best[end] = score;
                from[end] = start;
                ids[end] = it->id;
            }
        }
        if (!hasSingle) {
            const double score = best[start] + unkScore;
            if (from[start + 1] < 0 || score > best[start + 1]) {
                best[start + 1] = score;
                from[start + 1] = start;
                ids[start + 1] = kLatticeUnk;
            }
        }
    }
    std::vector<int> rev;
    for (int end = n; end > 0; end = from[end]) rev.push_back(ids[end]);
    // 词内连续的未知字符合成一个 <unk>；裁剪掉的 token 虽也映射成 <unk>，但不合并
    bool lastUnk = false;
    for (auto it = rev.rbegin(); it != rev.rend(); ++it) {
        const bool unk = *it == kLatticeUnk;
        if (!(unk && lastUnk)) out.push_back(unk ? kUnk : *it);
        lastUnk = unk;
    }
}

std::vector<int64_t> EouTokenizer::encode(const QString& text, int maxLength) const
{
    std::vector<int64_t> body;
    for (const QString& word : text.split(' ', Qt::SkipEmptyParts)) {
        std::u32string w(1, kMeta);
        for (const char32_t c : word.toUcs4()) w.push_back(c);
        encodeWord(w, body);
    }
    const size_t keep = std::min(body.size(), size_t(std::max(0, maxLength - 2)));
    std::vector<int64_t> ids;
    ids.reserve(keep + 2);
    ids.push_back(kBos);
    ids.insert(ids.end(), body.end() - keep, body.end());
    ids.push_back(kEos);
    return ids;
}
