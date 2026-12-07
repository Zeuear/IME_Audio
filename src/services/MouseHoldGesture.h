#pragma once
#include <QObject>
#include <QPoint>
#include <QTimer>
#include <functional>

// @brief 鼠标长按手势：把"某个键按下 → 超过阈值 → 松开"识别成 holdStarted / holdEnded。
//        只吃按键编号、时间和光标位置，不碰钩子和工作流，便于单测。
//        按住期间光标离开按下位置（拖选文字、拖动窗口）不算长按：这些操作同样要按住左键超过阈值，
//        不排除的话每次拖选松手都会冒出录音浮标。
class MouseHoldGesture : public QObject
{
    Q_OBJECT
public:
    // 与 libuiohook 的 MOUSE_BUTTON1（左键）同值（见 uiohook.h）；写在这里是为了让手势逻辑不依赖该库的头文件
    static constexpr int kButtonLeft = 1;
    // 阈值时光标离按下位置超过这个距离（逻辑像素）就按拖动处理；手按着不动时指针有几像素抖动，要容得下
    static constexpr int kMoveTolerancePx = 8;

    explicit MouseHoldGesture(QObject* parent = nullptr);

    // 关闭时丢弃进行中的手势；若此刻已经算作"长按中"，补发 holdEnded，免得录音没人停
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }
    void configure(int button, int holdMs);
    int button() const { return m_button; }
    int holdMs() const { return m_holdMs; }
    // 光标位置来源，默认取系统光标；单测注入假位置
    void setCursorProvider(std::function<QPoint()> provider);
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
    int m_button = kButtonLeft;
    int m_holdMs = 500;
    bool m_down = false;       // 目标键当前是否按着
    bool m_holding = false;    // 已越过阈值
    QPoint m_pressPos;
    std::function<QPoint()> m_cursorPos;
    QTimer m_timer;
};
