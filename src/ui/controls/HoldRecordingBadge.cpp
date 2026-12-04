#include "HoldRecordingBadge.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <cmath>

namespace {
constexpr int kWidth = 240;
constexpr int kHeight = 240;
constexpr int kOrb = 40;                   // 圆球半径
constexpr QPointF kOrbCenter{ 120.0, 100.0 };
constexpr int kPulsePeriodMs = 1800;
const QColor kPink(244, 114, 168);
}

HoldRecordingBadge::HoldRecordingBadge(QWidget* parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFixedSize(kWidth, kHeight);

    m_tick.setInterval(33);   // ~30 fps：脉冲环要流畅，又不值得吃满 CPU
    connect(&m_tick, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
}

void HoldRecordingBadge::begin(const QPoint& anchor)
{
    place(anchor);
    m_clock.start();
    m_tick.start();
    show();
    raise();
}

void HoldRecordingBadge::end()
{
    m_tick.stop();
    hide();
}

int HoldRecordingBadge::elapsedSeconds() const
{
    return m_clock.isValid() ? int(m_clock.elapsed() / 1000) : 0;
}

QString HoldRecordingBadge::timerText() const
{
    const int s = elapsedSeconds();
    return tr("Recording · %1").arg(QStringLiteral("%1:%2")
        .arg(s / 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0')));
}

void HoldRecordingBadge::place(const QPoint& anchor)
{
    QScreen* screen = QGuiApplication::screenAt(anchor);
    if (!screen) screen = QGuiApplication::primaryScreen();
    const QRect area = screen->availableGeometry();

    // 圆球在鼠标上方，计时胶囊正好落在指针附近；上方放不下（指针贴着屏幕顶）就改放到指针下方
    int top = anchor.y() - 150;
    if (top < area.top()) top = anchor.y() + 24;
    int left = anchor.x() - kWidth / 2;
    left = qBound(area.left(), left, area.right() - kWidth + 1);
    top = qBound(area.top(), top, area.bottom() - kHeight + 1);
    move(left, top);
}

void HoldRecordingBadge::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const qreal t = m_clock.isValid() ? qreal(m_clock.elapsed()) : 0.0;

    // 外扩脉冲环：两圈错开半个周期，半径向外扩 40px，透明度随之衰减
    for (int i = 0; i < 2; ++i) {
        const qreal phase = std::fmod(t / kPulsePeriodMs + i * 0.5, 1.0);
        const qreal r = kOrb + 14 + phase * 40;
        QColor c = kPink;
        c.setAlphaF(0.30 * (1.0 - phase));
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(kOrbCenter, r, r);
    }

    // 圆球外圈：半透明粗环
    QColor ring = kPink;
    ring.setAlphaF(0.45);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ring, 8));
    p.drawEllipse(kOrbCenter, kOrb + 8.0, kOrb + 8.0);

    p.setPen(Qt::NoPen);
    p.setBrush(kPink);
    p.drawEllipse(kOrbCenter, qreal(kOrb), qreal(kOrb));

    // 麦克风图标：胶囊 + 下方弧 + 支柱 + 底座，全部白色
    p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    const qreal cx = kOrbCenter.x(), cy = kOrbCenter.y();
    p.drawRoundedRect(QRectF(cx - 8, cy - 22, 16, 28), 8, 8);
    QPainterPath arc;
    arc.moveTo(cx - 15, cy - 2);
    arc.arcTo(QRectF(cx - 15, cy - 13, 30, 30), 180, 180);   // 向下凸的半圆
    p.drawPath(arc);
    p.drawLine(QPointF(cx, cy + 17), QPointF(cx, cy + 25));
    p.drawLine(QPointF(cx - 7, cy + 25), QPointF(cx + 7, cy + 25));

    // 计时胶囊
    QFont f = font();
    f.setBold(true);
    f.setPointSizeF(11);
    p.setFont(f);
    const QString text = timerText();
    const QFontMetrics fm(f);
    const int w = fm.horizontalAdvance(text) + 36;
    const QRectF pill(kWidth / 2.0 - w / 2.0, 170, w, 32);
    p.setPen(QPen(QColor(255, 255, 255, 28), 1));
    p.setBrush(QColor(22, 24, 30, 235));
    p.drawRoundedRect(pill, 16, 16);
    p.setPen(kPink);
    p.drawText(pill, Qt::AlignCenter, text);
}
