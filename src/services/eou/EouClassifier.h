#pragma once
#include <QString>
#include <memory>

#include "EouTokenizer.h"

// @brief "句子完成"文字分类器（多语言 MiniLM，ONNX）。
// 听写时 VAD 会在句中停顿处切段，识别结果判成没说完的段扣下，与下一段音频合并重识别。
// 模型目录含 model.onnx 与 vocab.tsv（tools/csc_bench/eou_export.py 导出）。
class EouClassifier {
public:
    EouClassifier();
    ~EouClassifier();

    bool load(const QString& modelDir);
    bool isLoaded() const;

    // 说完的概率 0..1；未加载或出错返回 -1
    float completeProbability(const QString& text) const;

private:
    struct Session;
    EouTokenizer m_tokenizer;
    std::unique_ptr<Session> m_session;
};
