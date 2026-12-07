#include "MouseHoldGesture.h"

#include <QCursor>

MouseHoldGesture::MouseHoldGesture(QObject* parent)
    : QObject(parent)
    , m_cursorPos([] { return QCursor::pos(); })
{
    m_timer.setSingleShot(true);
    // 精确计时：默认的粗粒度定时器在 Windows 上会有十几毫秒误差，300ms 档位下肉眼可见
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        if (!m_down || !m_enabled) return;
        const QPoint moved = m_cursorPos() - m_pressPos;
        if (moved.x() * moved.x() + moved.y() * moved.y() > kMoveTolerancePx * kMoveTolerancePx) return;
        m_holding = true;
        emit holdStarted();
    });
}

void MouseHoldGesture::setEnabled(bool enabled)
{
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) cancel();
}

void MouseHoldGesture::configure(int button, int holdMs)
{
    m_button = button;
    m_holdMs = holdMs;
    // 换键或换时长时进行中的那一次按键按旧规则判定，没法延续，直接作废
    cancel();
}

void MouseHoldGesture::setCursorProvider(std::function<QPoint()> provider)
{
    m_cursorPos = std::move(provider);
}

void MouseHoldGesture::onButtonPressed(int button)
{
    if (!m_enabled || button != m_button || m_down) return;
    m_down = true;
    m_pressPos = m_cursorPos();
    m_timer.start(m_holdMs);
}

void MouseHoldGesture::onButtonReleased(int button)
{
    if (button != m_button || !m_down) return;
    cancel();
}

void MouseHoldGesture::cancel()
{
    m_timer.stop();
    const bool wasHolding = m_holding;
    m_down = false;
    m_holding = false;
    if (wasHolding) emit holdEnded();
}
