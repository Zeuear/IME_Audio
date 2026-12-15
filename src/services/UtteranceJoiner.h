#pragma once
#include <QString>

// @brief 连续听写时把一句句结果接成连贯文字。
// VAD 在句中停顿处也会切段，识别器又给每段补句号，直接输出就是"便如潮水般。涌入视野"。
// 所以中文段尾的句号先扣下，等下一句来了按两句间的停顿定：停得短补逗号，停得久补句号，
// 隔太久（可能已换了位置输入）不补。西文段之间补空格。
class UtteranceJoiner {
public:
    static constexpr int kCommaMaxGapMs = 2000;
    static constexpr int kFreshStartGapMs = 8000;

    void reset() { m_tail = Tail::None; }

    // gapMs：与上一句之间的停顿；< 0 表示本次录音的第一句
    QString join(const QString& text, int gapMs);

    // 录音结束时补上扣下的句号；没有扣下的返回空
    QString finish();

private:
    enum class Tail {
        None,       // 已有逗号、问号等收尾，下一句直接接
        Period,     // 中文段尾的句号被扣下
        Bare,       // 中文段尾没有标点（短语）
        Western,    // 西文：下一句前补空格
    };
    Tail m_tail = Tail::None;
    bool m_japanese = false;
};
