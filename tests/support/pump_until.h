#pragma once
// 测试用的事件循环等待：按条件等，而不是睡一个固定时长。
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QThread>

// 条件满足并连续保持 stableMs 才返回（动画刚到位的瞬间条件可能抖动），最多等 maxMs。
// 比固定 pump 省时间：动画一落定就走，慢机器上又不会因睡得不够而误报。
template <typename Pred>
bool pumpUntil(Pred pred, int maxMs, int stableMs = 50) {
    QElapsedTimer total, held;
    total.start();
    bool holding = false;
    while (total.elapsed() < maxMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        if (pred()) {
            if (!holding) { holding = true; held.start(); }
            if (held.elapsed() >= stableMs) return true;
        } else {
            holding = false;
        }
        QThread::msleep(5);
    }
    return false;
}
