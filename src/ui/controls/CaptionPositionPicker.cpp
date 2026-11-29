#include "CaptionPositionPicker.h"

#include <QEvent>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QScreen>
#include <algorithm>
#include <cmath>

namespace {

constexpr qreal kScreenRadius = 3;
constexpr qreal kBezel = 9;               // 显示器黑边的宽度
constexpr qreal kBezelRadius = 11;
constexpr int kMaxHeight = 220;           // 竖屏或很宽的控件上缩略屏幕也不会无限长高
constexpr double kSnapPx = 7;             // 缩略图上的磁吸距离
constexpr double kNudgeFraction = 0.02;   // 方向键每次移动屏幕的 2%
constexpr double kHandleFraction = 0.46;    // 把手宽度占缩略屏幕宽度的比例
constexpr double kHandleMinWidth = 60;      // 缩略图很小时也要抓得住（像素）
constexpr double kHandleAspect = 2.7;       // 宽 : 高，大致是悬浮窗字幕卡片（两行字加一排频谱）的样子

}  // namespace

CaptionPositionPicker::CaptionPositionPicker(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("caption_position_picker"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    // 宽度跟随所在列（和旁边的 SpinBox 同宽），高度由宽度和屏幕比例决定（fitHeight）
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setToolTip(tr("Drag the caption to place it anywhere on screen. Hold Alt to turn off snapping"));
}

QRect CaptionPositionPicker::screenGeometry() const
{
    if (m_geoOverride.isValid()) return m_geoOverride;
    const QScreen* s = screen();
    if (!s) s = QGuiApplication::primaryScreen();
    return s ? s->availableGeometry() : QRect(0, 0, 1920, 1080);
}

void CaptionPositionPicker::setScreenGeometry(const QRect& geo)
{
    m_geoOverride = geo;
    fitHeight();
    update();
}

void CaptionPositionPicker::setPlacement(const QPointF& placement)
{
    const QPointF p = CaptionPlacement::clamped(placement);
    if (p == m_placement) return;
    m_placement = p;
    update();
}

int CaptionPositionPicker::idealHeight(int w) const
{
    const QRect g = screenGeometry();
    const double aspect = double(g.height()) / std::max(1, g.width());
    const double frame = 2 + 2 * kBezel;   // 外框线加两侧黑边
    return std::min(kMaxHeight, int(std::lround((w - frame) * aspect + frame)));
}

QSize CaptionPositionPicker::sizeHint() const
{
    return QSize(160, idealHeight(160));
}

void CaptionPositionPicker::fitHeight()
{
    const int h = idealHeight(width());
    if (minimumHeight() != h || maximumHeight() != h) setFixedHeight(h);   // 改变固定高度会通知布局重排
}

void CaptionPositionPicker::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fitHeight();
}

void CaptionPositionPicker::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    fitHeight();   // 窗口可能被拖到了别的屏幕，比例变了
}

QRectF CaptionPositionPicker::screenRect() const
{
    // 在控件内尽量放大、保持屏幕宽高比，靠左上：和左边的标签、旁边的输入框对齐
    const QRectF avail = QRectF(rect()).adjusted(1 + kBezel, 1 + kBezel, -1 - kBezel, -1 - kBezel);
    const QRect g = screenGeometry();
    const double aspect = double(g.height()) / std::max(1, g.width());
    const double w = std::min(avail.width(), avail.height() / aspect);
    return QRectF(avail.left(), avail.top(), w, w * aspect);
}

double CaptionPositionPicker::scale() const
{
    return screenRect().width() / std::max(1, screenGeometry().width());
}

QSize CaptionPositionPicker::handleSize() const
{
    const QRectF s = screenRect();
    const double wPx = std::min(s.width() * 0.5, std::max(s.width() * kHandleFraction, kHandleMinWidth));
    const double k = std::max(1e-6, scale());
    return QSize(int(std::lround(wPx / k)), int(std::lround(wPx / kHandleAspect / k)));
}

QRectF CaptionPositionPicker::barRectFor(const QPointF& placement) const
{
    // 把手和真实字幕共用同一套位置换算（贴边线、左右留白），只是卡片大小不同
    const QRect geo = screenGeometry();
    const QRect card = CaptionPlacement::cardRect(geo, handleSize(), placement);
    const QRectF s = screenRect();
    const double k = scale();
    return QRectF(s.left() + (card.left() - geo.left()) * k, s.top() + (card.top() - geo.top()) * k,
                  card.width() * k, card.height() * k);
}

QPointF CaptionPositionPicker::toScreenPoint(const QPointF& widgetPos) const
{
    const QRectF s = screenRect();
    const QRect geo = screenGeometry();
    const double k = std::max(1e-6, scale());
    return QPointF(geo.left() + (widgetPos.x() - s.left()) / k, geo.top() + (widgetPos.y() - s.top()) / k);
}

void CaptionPositionPicker::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (!isEnabled()) p.setOpacity(0.45);

    const QPalette& pal = palette();
    const QRectF s = screenRect();

    // 显示器：黑边外壳里是屏幕，屏幕底色和输入框一致
    const QRectF body = s.adjusted(-kBezel, -kBezel, kBezel, kBezel);
    p.setPen(QPen(hasFocus() ? pal.color(QPalette::Highlight) : QColor(255, 255, 255, 40), 1));
    p.setBrush(QColor(22, 23, 26));
    p.drawRoundedRect(body.adjusted(0.5, 0.5, -0.5, -0.5), kBezelRadius, kBezelRadius);
    p.setPen(Qt::NoPen);
    p.setBrush(m_fieldColor.isValid() ? m_fieldColor : pal.color(QPalette::Base));
    p.drawRoundedRect(s, kScreenRadius, kScreenRadius);

    // 吸附时画出对齐线，让人看出是吸在了哪里
    if (m_dragging && (m_snapX != CaptionPlacement::SnapX::None || m_snapY != CaptionPlacement::SnapY::None)) {
        QColor guide = pal.color(QPalette::Highlight);
        guide.setAlpha(150);
        p.setPen(QPen(guide, 1, Qt::DashLine));
        const double k = scale();
        const double sideX = CaptionPlacement::kSideMargin * k;
        const double edgeY = CaptionPlacement::kEdgeMargin * k;
        switch (m_snapX) {
        case CaptionPlacement::SnapX::Left:
            p.drawLine(QPointF(s.left() + sideX, s.top()), QPointF(s.left() + sideX, s.bottom())); break;
        case CaptionPlacement::SnapX::Right:
            p.drawLine(QPointF(s.right() - sideX, s.top()), QPointF(s.right() - sideX, s.bottom())); break;
        case CaptionPlacement::SnapX::Center:
            p.drawLine(QPointF(s.center().x(), s.top()), QPointF(s.center().x(), s.bottom())); break;
        case CaptionPlacement::SnapX::None: break;
        }
        switch (m_snapY) {
        case CaptionPlacement::SnapY::Top:
            p.drawLine(QPointF(s.left(), s.top() + edgeY), QPointF(s.right(), s.top() + edgeY)); break;
        case CaptionPlacement::SnapY::Bottom:
            p.drawLine(QPointF(s.left(), s.bottom() - edgeY), QPointF(s.right(), s.bottom() - edgeY)); break;
        case CaptionPlacement::SnapY::Middle:
            p.drawLine(QPointF(s.left(), s.center().y()), QPointF(s.right(), s.center().y())); break;
        case CaptionPlacement::SnapY::None: break;
        }
    }

    paintHandle(p, barRect());
}

// 把手画成悬浮窗字幕卡片的样子：深色（浅色主题下是浅色）圆角卡片，两道横杠代替文字，底下一排频谱条。
// 拖动时描一圈高亮边，让人知道抓住了
void CaptionPositionPicker::paintHandle(QPainter& p, const QRectF& b) const
{
    const QPalette& pal = palette();
    const bool dark = pal.color(QPalette::Window).lightness() < 128;
    const QColor top = dark ? QColor(30, 33, 40) : QColor(255, 255, 255);
    const QColor bottom = dark ? QColor(20, 22, 28) : QColor(240, 242, 246);
    const QColor edge = dark ? QColor(255, 255, 255, 46) : QColor(0, 0, 0, 40);
    const QColor textMain = dark ? QColor(0xf2, 0xf4, 0xf8) : QColor(0x20, 0x24, 0x2a);
    const QColor textDim = dark ? QColor(0x7f, 0x87, 0x96) : QColor(0x8d, 0x94, 0x9e);

    const qreal radius = std::min(b.height() * 0.26, 10.0);
    // 一层淡淡的投影，让卡片从缩略屏幕上浮起来
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, dark ? 70 : 30));
    p.drawRoundedRect(b.translated(0, 1.5), radius, radius);

    QLinearGradient grad(b.topLeft(), b.bottomLeft());
    grad.setColorAt(0, top);
    grad.setColorAt(1, bottom);
    p.setBrush(grad);
    QColor border = m_dragging ? pal.color(QPalette::Highlight) : edge;
    p.setPen(QPen(border, m_dragging ? 1.6 : 1.0));
    p.drawRoundedRect(b.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

    // 两道横杠：第一道是已定稿的字，第二道短些、颜色淡，是还没定稿的字
    p.setPen(Qt::NoPen);
    const qreal dashH = std::max<qreal>(2.0, b.height() * 0.09);
    const qreal w1 = b.width() * 0.72, w2 = b.width() * 0.46;
    p.setBrush(textMain);
    p.drawRoundedRect(QRectF(b.center().x() - w1 / 2, b.top() + b.height() * 0.2, w1, dashH), dashH / 2, dashH / 2);
    p.setBrush(textDim);
    p.drawRoundedRect(QRectF(b.center().x() - w2 / 2, b.top() + b.height() * 0.2 + dashH * 2.0, w2, dashH), dashH / 2, dashH / 2);

    // 频谱条：蓝到紫的渐变，高度错落，和悬浮窗一致
    constexpr int kBars = 15;
    const qreal rowW = b.width() * 0.56;
    const qreal barW = std::max<qreal>(1.5, rowW / kBars * 0.55);
    const qreal gap = (rowW - barW * kBars) / (kBars - 1);
    const qreal rowH = b.height() * 0.22;
    const qreal cy = b.bottom() - b.height() * 0.2 - rowH / 2;
    static const double kShape[kBars] = { 0.35, 0.5, 0.7, 0.55, 0.85, 1.0, 0.75, 0.6, 0.9, 0.7, 0.5, 0.65, 0.45, 0.35, 0.3 };
    qreal x = b.center().x() - rowW / 2;
    for (int i = 0; i < kBars; ++i) {
        const qreal t = i / (kBars - 1.0);
        p.setBrush(QColor::fromRgbF(0.231 + (0.545 - 0.231) * t, 0.510 + (0.361 - 0.510) * t, 0.965 + (0.965 - 0.965) * t));
        const qreal bh = std::max<qreal>(barW, rowH * kShape[i]);
        p.drawRoundedRect(QRectF(x, cy - bh / 2, barW, bh), barW / 2, barW / 2);
        x += barW + gap;
    }
}

void CaptionPositionPicker::updateCursor(const QPointF& pos)
{
    if (m_dragging) setCursor(Qt::ClosedHandCursor);
    else if (barRect().contains(pos)) setCursor(Qt::OpenHandCursor);
    else if (screenRect().contains(pos)) setCursor(Qt::PointingHandCursor);
    else unsetCursor();
}

void CaptionPositionPicker::dragTo(const QPointF& widgetPos, bool snapEnabled)
{
    const QRect geo = screenGeometry();
    const QPointF center = toScreenPoint(widgetPos - m_grabOffset);
    QPointF p = CaptionPlacement::fromCardCenter(geo, handleSize(), center);
    m_snapX = CaptionPlacement::SnapX::None;
    m_snapY = CaptionPlacement::SnapY::None;
    if (snapEnabled) {
        const auto r = CaptionPlacement::snap(geo, handleSize(), p, kSnapPx / std::max(1e-6, scale()));
        p = r.placement;
        m_snapX = r.x;
        m_snapY = r.y;
    }
    m_placement = p;
    update();
    emit previewRequested(m_placement);
}

void CaptionPositionPicker::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !screenRect().contains(event->position())) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QRectF bar = barRect();
    // 按在字幕条上：保持抓取点不变，条不会跳；按在空白处：条中心直接跳到鼠标处，然后可以继续拖
    m_grabOffset = bar.contains(event->position()) ? event->position() - bar.center() : QPointF(0, 0);
    m_before = m_placement;
    m_dragging = true;
    setCursor(Qt::ClosedHandCursor);
    setFocus(Qt::MouseFocusReason);
    dragTo(event->position(), !(event->modifiers() & Qt::AltModifier));
}

void CaptionPositionPicker::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragging) dragTo(event->position(), !(event->modifiers() & Qt::AltModifier));
    else updateCursor(event->position());
    QWidget::mouseMoveEvent(event);
}

void CaptionPositionPicker::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        finishDrag(true);
        updateCursor(event->position());
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void CaptionPositionPicker::finishDrag(bool commit)
{
    if (!m_dragging) return;
    m_dragging = false;
    m_snapX = CaptionPlacement::SnapX::None;
    m_snapY = CaptionPlacement::SnapY::None;
    if (!commit) m_placement = m_before;
    update();
    emit previewEnded();
    if (commit) emit placementChosen(m_placement);
}

void CaptionPositionPicker::nudge(int dx, int dy)
{
    // 按「看得见的位置」移动：从收进屏幕后的卡片矩形出发，否则边缘处按方向键会毫无反应
    const QRect geo = screenGeometry();
    const QRect cur = CaptionPlacement::cardRect(geo, handleSize(), m_placement);
    const QPointF center(cur.center().x() + 0.5 + dx * kNudgeFraction * geo.width(),
                         cur.center().y() + 0.5 + dy * kNudgeFraction * geo.height());
    m_placement = CaptionPlacement::fromCardCenter(geo, handleSize(), center);
    update();
    emit placementChosen(m_placement);
}

void CaptionPositionPicker::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        if (m_dragging) { finishDrag(false); return; }
        break;
    case Qt::Key_Left: nudge(-1, 0); return;
    case Qt::Key_Right: nudge(1, 0); return;
    case Qt::Key_Up: nudge(0, -1); return;
    case Qt::Key_Down: nudge(0, 1); return;
    case Qt::Key_Home:
        m_placement = CaptionPlacement::defaultPlacement();
        update();
        emit placementChosen(m_placement);
        return;
    default: break;
    }
    QWidget::keyPressEvent(event);
}

void CaptionPositionPicker::focusOutEvent(QFocusEvent* event)
{
    finishDrag(false);
    QWidget::focusOutEvent(event);
}

void CaptionPositionPicker::hideEvent(QHideEvent* event)
{
    // 页面被切走时不会再收到鼠标事件，预览会一直挂在屏幕上
    finishDrag(false);
    QWidget::hideEvent(event);
}

void CaptionPositionPicker::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::EnabledChange && !isEnabled()) finishDrag(false);
    if (event->type() == QEvent::EnabledChange || event->type() == QEvent::PaletteChange
        || event->type() == QEvent::ApplicationPaletteChange)
        update();
    QWidget::changeEvent(event);
}
