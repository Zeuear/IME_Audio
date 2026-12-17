#include "RevealHandle.h"
#include <QPainter>

namespace {
constexpr int kDurationMs = 220;
constexpr qreal kRise = 6.0;   // 浮出时从下往上移动的距离
}

RevealHandle::RevealHandle(QWidget* parent) : QAbstractButton(parent)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    m_anim.setDuration(kDurationMs);
    m_anim.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_shown = v.toReal();
        update();
    });
    connect(this, &QAbstractButton::toggled, this, [this](bool on) {
        animateTo(on || underMouse() ? 1.0 : 0.0);
        update();
    });
}

void RevealHandle::animateTo(qreal target)
{
    m_anim.stop();
    m_anim.setStartValue(m_shown);
    m_anim.setEndValue(target);
    m_anim.start();
}

void RevealHandle::enterEvent(QEnterEvent* event)
{
    animateTo(1.0);
    QAbstractButton::enterEvent(event);
}

void RevealHandle::leaveEvent(QEvent* event)
{
    if (!isChecked()) animateTo(0.0);
    QAbstractButton::leaveEvent(event);
}

void RevealHandle::paintEvent(QPaintEvent*)
{
    if (m_shown <= 0.0) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(m_shown);

    const QPointF c(width() / 2.0, height() / 2.0 + (1.0 - m_shown) * kRise);
    QColor pill = palette().color(QPalette::Text);
    pill.setAlpha(underMouse() ? 32 : 18);
    p.setPen(Qt::NoPen);
    p.setBrush(pill);
    p.drawRoundedRect(QRectF(c.x() - 28, c.y() - 10, 56, 20), 10, 10);

    const qreal dy = isChecked() ? 3.0 : -3.0;
    QPen pen(palette().color(QPalette::Text), 1.8);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    const QPointF points[] = { { c.x() - 7, c.y() - dy }, { c.x(), c.y() + dy }, { c.x() + 7, c.y() - dy } };
    p.drawPolyline(points, 3);
}
