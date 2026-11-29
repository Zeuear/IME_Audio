#include "CaptionPreview.h"

#include <QFont>
#include <QFontMetrics>
#include <QPainter>

#include "ui/format/CaptionPlacement.h"

namespace {
constexpr int kPadH = 18;
constexpr int kPadV = 12;
constexpr int kBarsRow = 14;
constexpr int kGap = 8;
constexpr int kMinWidth = 220;
constexpr int kBars = 16;
}  // namespace

CaptionPreview::CaptionPreview(QWidget* parent) : QWidget(parent)
{
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::WindowTransparentForInput | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    relayout();
}

void CaptionPreview::setFontSize(int pt)
{
    if (pt == m_fontPt) return;
    m_fontPt = pt;
    relayout();
    update();
}

void CaptionPreview::relayout()
{
    QFont f = font();
    f.setPointSizeF(m_fontPt);
    const QFontMetrics fm(f);
    const int textW = fm.horizontalAdvance(tr("Live caption preview"));
    m_card = QSize(qMax(kMinWidth, textW + 2 * kPadH), kPadV + fm.height() + kGap + kBarsRow + kPadV);
    resize(m_card);
}

void CaptionPreview::showAt(const QRect& screenGeometry, const QPointF& placement)
{
    relayout();
    // 位置算法和悬浮窗共用同一个函数，预览与真实字幕才不会错位
    const QRect card = CaptionPlacement::cardRect(screenGeometry, m_card, placement);
    move(card.topLeft());
    show();
    raise();
}

void CaptionPreview::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(32, 32, 32, 235));
    p.drawRoundedRect(QRectF(rect()), 14, 14);

    QFont f = font();
    f.setPointSizeF(m_fontPt);
    p.setFont(f);
    p.setPen(QColor(235, 235, 235));
    const QFontMetrics fm(f);
    p.drawText(QRect(kPadH, kPadV, width() - 2 * kPadH, fm.height()), Qt::AlignCenter, tr("Live caption preview"));

    // 底部一排示意频谱条，和真实悬浮窗的样子一致
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(96, 165, 250, 170));
    const qreal barW = 3, space = 4;
    const qreal total = kBars * barW + (kBars - 1) * space;
    qreal x = (width() - total) / 2.0;
    const qreal y0 = height() - kPadV - kBarsRow;
    for (int i = 0; i < kBars; ++i) {
        const qreal h = 5 + (i % 5) * 2;
        p.drawRoundedRect(QRectF(x, y0 + (kBarsRow - h) / 2.0, barW, h), 1.5, 1.5);
        x += barW + space;
    }
}
