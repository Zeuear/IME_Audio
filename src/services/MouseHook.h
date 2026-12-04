#pragma once
#include <QObject>
#include <QString>
#include <atomic>
#include <thread>

// @brief 全局鼠标键钩子（libuiohook）。钩子线程里只做转发，所有信号都排队回到本对象所在线程。
//        只转发中键 / 侧键 1 / 侧键 2：左右键的点击量大，且长按它们没有意义。
class MouseHook : public QObject
{
    Q_OBJECT
public:
    explicit MouseHook(QObject* parent = nullptr);
    ~MouseHook() override;

    void start();   // 重复调用无副作用；失败会发 failed
    void stop();
    bool isRunning() const { return m_running.load(); }
    // libuiohook 错误码 → 给用户看的中文原因
    static QString describeError(int code);

signals:
    void buttonPressed(int button);
    void buttonReleased(int button);
    // 钩子没装上或中途退出；code 是 libuiohook 的错误码
    void failed(int code);

private:
    void run();

    std::thread m_thread;
    std::atomic<bool> m_running { false };
};
