#pragma once
#include <QHash>
#include <QString>
#include <cstdint>
#include <vector>

// @brief XLM-R 的 SentencePiece Unigram 分词（只做推理用的切分），与 HuggingFace tokenizers 结果一致。
// 词表来自 tools/csc_bench/eou_export.py 导出的 vocab.tsv：每行 "piece\tscore\tid"，
// id 是裁剪后的嵌入行号，所以切分仍按完整词表，只在输出时换成新 id。
class EouTokenizer {
public:
    static constexpr int kBos = 0;
    static constexpr int kPad = 1;
    static constexpr int kEos = 2;
    static constexpr int kUnk = 3;

    bool load(const QString& vocabPath);
    bool isLoaded() const { return !m_pieces.isEmpty(); }

    // 已归一化的文字 → <s> … </s>；超长时保留末尾（句尾才决定说完没有）
    std::vector<int64_t> encode(const QString& text, int maxLength = 64) const;

    // 训练时的文字清洗：NFKC、去标点、合并空白；不含汉字和天城文时转小写
    static QString normalize(const QString& text);

    // 测试用：直接装入词表
    void addPiece(const QString& piece, double score, int id);

private:
    struct Piece {
        double score;
        int id;
    };
    void encodeWord(const std::u32string& word, std::vector<int64_t>& out) const;

    QHash<QString, Piece> m_pieces;
    int m_maxPieceLen = 0;
    double m_minScore = 0.0;
};
