#pragma once
#include <QElapsedTimer>
#include <QPoint>
#include <QTimer>
#include <QWidget>

// @brief 鼠标长按录音时的浮标：粉色麦克风圆球 + 外扩的脉冲环 + "正在录音 · 00:02" 计时胶囊。
//        点击穿透、不抢焦点：用户按着鼠标键，浮标不能拦下他的下一个动作。
class HoldRecordingBadge : public QWidget
{
    Q_OBJECT
public:
    explicit HoldRecordingBadge(QWidget* parent = nullptr);

    // anchor：鼠标当前的屏幕坐标，浮标出现在它上方；计时从 0 重新开始
    void begin(const QPoint& anchor);
    void end();

    int elapsedSeconds() const;
    // 计时胶囊上的文字，如 "正在录音 · 00:02"；单独暴露给测试
    QString timerText() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void place(const QPoint& anchor);

    QTimer m_tick;
    QElapsedTimer m_clock;
};
