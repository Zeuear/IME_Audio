#pragma once
#include <QElapsedTimer>
#include <QPoint>
#include <QPointF>
#include <QTimer>
#include <QWidget>

// @brief 鼠标长按录音时的浮标：指针上方一枚淡紫色小胶囊（呼吸的麦克风圆点 + "正在录音 · 00:02"）。
//        出现时淡入并轻轻上浮，结束时淡出下沉；录音期间缓动跟随指针，不会一下一下跳。
//        点击穿透、不抢焦点：用户按着鼠标键，浮标不能拦下他的下一个动作。
class HoldRecordingBadge : public QWidget
{
    Q_OBJECT
public:
    explicit HoldRecordingBadge(QWidget* parent = nullptr);

    // anchor：鼠标当前的屏幕坐标，浮标出现在它上方；计时从 0 重新开始
    void begin(const QPoint& anchor);
    // 开始淡出，淡出结束后才真正隐藏；淡出途中再次 begin 会接着当前透明度重新淡入
    void end();

    int elapsedSeconds() const;
    // 计时胶囊上的文字，如 "正在录音 · 00:02"；单独暴露给测试
    QString timerText() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void onTick();
    // 指针对应的浮标左上角目标位置（已夹在屏幕可用区域内）
    QPointF targetFor(const QPoint& anchor) const;
    // 当前可见度 0~1：淡入阶段随时间升到 1，淡出阶段从结束那一刻的值降到 0
    qreal level() const;

    QTimer m_tick;
    QElapsedTimer m_clock;       // 录音计时
    QElapsedTimer m_animClock;   // 淡入 / 淡出的起点
    bool m_ending = false;
    qreal m_startLevel = 0.0;    // 本次淡入 / 淡出起跳时的可见度，保证中途切换不跳变
    QPointF m_pos;               // 浮点位置：逐帧向目标缓动，取整后才 move，避免取整误差累积成停滞
};
