#pragma once
#include <QList>
#include <QPushButton>
#include <QTimer>

class QAction;
class QEnterEvent;
class QFrame;
class QVBoxLayout;

// @brief 悬停时在正下方弹出一列菜单项的按钮：点按钮本身照常触发 clicked，菜单项走 QAction。
// 不用 QMenu 做悬停弹层：QMenu 会抓住鼠标，用户从菜单移回按钮点一下会被它吃掉。
// 这里的弹层是不抢鼠标的小窗口，是否收起由光标位置轮询决定；
// 键盘（向下键）和右键走真正的 QMenu，触屏、读屏也能用到同样的菜单项。
class HoverMenuButton : public QPushButton
{
    Q_OBJECT
public:
    static constexpr int kOpenDelayMs = 150;    // 停在按钮上多久才弹出，避免划过时闪一下
    static constexpr int kCloseDelayMs = 200;   // 光标离开按钮和弹层多久后收起

    explicit HoverMenuButton(QWidget* parent = nullptr);

    // 菜单项的文字、可用状态由 action 决定，改了会同步到弹层里的行
    void addMenuAction(QAction* action);
    QList<QAction*> menuActions() const { return m_actions; }

    bool popupVisible() const;
    void showPopup();
    void hidePopup();

signals:
    void popupShown();

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void watchCursor();
    void execMenu();

    QList<QAction*> m_actions;
    QFrame* m_popup = nullptr;
    QVBoxLayout* m_popupLayout = nullptr;
    QTimer m_openTimer;
    QTimer m_watchTimer;
    int m_outsideMs = 0;
};
