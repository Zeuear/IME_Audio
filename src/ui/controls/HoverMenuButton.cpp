#include "HoverMenuButton.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QCursor>
#include <QFrame>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QScreen>
#include <QVBoxLayout>
#include <algorithm>

namespace {
constexpr int kWatchIntervalMs = 80;
}

HoverMenuButton::HoverMenuButton(QWidget* parent)
    : QPushButton(parent)
{
    m_openTimer.setSingleShot(true);
    m_openTimer.setInterval(kOpenDelayMs);
    connect(&m_openTimer, &QTimer::timeout, this, &HoverMenuButton::showPopup);

    m_watchTimer.setInterval(kWatchIntervalMs);
    connect(&m_watchTimer, &QTimer::timeout, this, &HoverMenuButton::watchCursor);

    // 点按钮本身是直接执行默认动作，弹层此时该收起
    connect(this, &QPushButton::clicked, this, &HoverMenuButton::hidePopup);
}

void HoverMenuButton::addMenuAction(QAction* action)
{
    m_actions << action;

    if (!m_popup) {
        // Qt::ToolTip：不抢焦点也不抓鼠标；父对象设为按钮，随它一起销毁
        m_popup = new QFrame(this, Qt::ToolTip);
        m_popup->setObjectName(QStringLiteral("hover_menu_popup"));
        m_popup->setAttribute(Qt::WA_ShowWithoutActivating);
        m_popup->setAutoFillBackground(true);
        m_popup->setStyleSheet(QStringLiteral(
            "QFrame#hover_menu_popup { border: 1px solid palette(mid); background: palette(window); }"
            "QFrame#hover_menu_popup QPushButton { border: none; background: transparent; text-align: left;"
            " padding: 6px 14px; min-height: 18px; }"
            "QFrame#hover_menu_popup QPushButton:hover { background: palette(highlight); color: palette(highlighted-text); }"
            "QFrame#hover_menu_popup QPushButton:disabled { color: palette(mid); background: transparent; }"));
        m_popupLayout = new QVBoxLayout(m_popup);
        m_popupLayout->setContentsMargins(1, 1, 1, 1);
        m_popupLayout->setSpacing(0);
    }

    auto* row = new QPushButton(m_popup);
    row->setFlat(true);
    row->setFocusPolicy(Qt::NoFocus);
    row->setCursor(Qt::PointingHandCursor);
    const auto sync = [row, action]() {
        row->setText(action->text());
        row->setEnabled(action->isEnabled());
    };
    sync();
    connect(action, &QAction::changed, row, sync);
    connect(row, &QPushButton::clicked, this, [this, action]() {
        hidePopup();
        action->trigger();
    });
    m_popupLayout->addWidget(row);
}

bool HoverMenuButton::popupVisible() const
{
    return m_popup && m_popup->isVisible();
}

void HoverMenuButton::showPopup()
{
    if (!m_popup || m_actions.isEmpty() || !isEnabled() || !isVisible() || m_popup->isVisible()) return;

    m_popup->adjustSize();
    const int w = std::max(width(), m_popup->sizeHint().width());
    m_popup->resize(w, m_popup->sizeHint().height());

    // 紧贴按钮正下方、左边缘对齐；按钮靠近屏幕右边时往左挪，别伸出屏幕
    QPoint pos = mapToGlobal(QPoint(0, height()));
    if (const QScreen* screen = QGuiApplication::screenAt(pos)) {
        const QRect avail = screen->availableGeometry();
        pos.setX(std::clamp(pos.x(), avail.left(), std::max(avail.left(), avail.right() - w + 1)));
    }
    m_popup->move(pos);
    m_popup->show();
    m_outsideMs = 0;
    m_watchTimer.start();
    emit popupShown();
}

void HoverMenuButton::hidePopup()
{
    m_openTimer.stop();
    m_watchTimer.stop();
    if (m_popup) m_popup->hide();
}

// 光标既不在按钮上也不在弹层上超过 kCloseDelayMs 才收起，
// 从按钮移向菜单的途中不会闪退
void HoverMenuButton::watchCursor()
{
    if (!popupVisible()) {
        m_watchTimer.stop();
        return;
    }
    const QPoint cursor = QCursor::pos();
    const QRect buttonRect(mapToGlobal(QPoint(0, 0)), size());
    const QRect popupRect(m_popup->mapToGlobal(QPoint(0, 0)), m_popup->size());
    if (buttonRect.contains(cursor) || popupRect.contains(cursor)) {
        m_outsideMs = 0;
        return;
    }
    m_outsideMs += kWatchIntervalMs;
    if (m_outsideMs >= kCloseDelayMs) hidePopup();
}

void HoverMenuButton::enterEvent(QEnterEvent* event)
{
    QPushButton::enterEvent(event);
    if (isEnabled() && !m_actions.isEmpty() && !popupVisible()) m_openTimer.start();
}

void HoverMenuButton::leaveEvent(QEvent* event)
{
    QPushButton::leaveEvent(event);
    m_openTimer.stop();
}

void HoverMenuButton::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Down && !m_actions.isEmpty()) {
        execMenu();
        return;
    }
    QPushButton::keyPressEvent(event);
}

void HoverMenuButton::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_actions.isEmpty()) {
        QPushButton::contextMenuEvent(event);
        return;
    }
    execMenu();
}

void HoverMenuButton::hideEvent(QHideEvent* event)
{
    hidePopup();
    QPushButton::hideEvent(event);
}

void HoverMenuButton::execMenu()
{
    hidePopup();
    QMenu menu(this);
    menu.addActions(m_actions);
    menu.exec(mapToGlobal(QPoint(0, height())));
}
