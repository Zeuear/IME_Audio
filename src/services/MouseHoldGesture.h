#pragma once
#include <QObject>
#include <QTimer>

// @brief 鼠标长按手势：把"某个键按下 → 超过阈值 → 松开"识别成 holdStarted / holdEnded。
//        只吃按键编号与时间，不碰钩子和工作流，便于单测。
class MouseHoldGesture : public QObject
{
    Q_OBJECT
public:
    // 与 libuiohook 的 MOUSE_BUTTON3/4/5 同值（见 uiohook.h）；写在这里是为了让手势逻辑不依赖该库的头文件
    static constexpr int kButtonMiddle  = 3;
    static constexpr int kButtonBack    = 4;
    static constexpr int kButtonForward = 5;

    explicit MouseHoldGesture(QObject* parent = nullptr);

    // 关闭时丢弃进行中的手势；若此刻已经算作"长按中"，补发 holdEnded，免得录音没人停
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }
    void configure(int button, int holdMs);
    int button() const { return m_button; }
    int holdMs() const { return m_holdMs; }
    bool isHolding() const { return m_holding; }

public slots:
    void onButtonPressed(int button);
    void onButtonReleased(int button);

signals:
    void holdStarted();
    void holdEnded();

private:
    void cancel();

    bool m_enabled = false;
    int m_button = kButtonMiddle;
    int m_holdMs = 500;
    bool m_down = false;       // 目标键当前是否按着
    bool m_holding = false;    // 已越过阈值
    QTimer m_timer;
};
