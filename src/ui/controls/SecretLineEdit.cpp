#include "ui/controls/SecretLineEdit.h"

#include <QAction>
#include <QEvent>

#include "ui/controls/ThemedIcon.h"

SecretLineEdit::SecretLineEdit(QWidget* parent) : QLineEdit(parent)
{
    setEchoMode(QLineEdit::Password);
    m_toggleAction = addAction(QIcon(), QLineEdit::TrailingPosition);
    connect(m_toggleAction, &QAction::triggered, this, [this]() { setRevealed(!m_revealed); });
    refreshIcon();
}

void SecretLineEdit::setRevealed(bool revealed)
{
    m_revealed = revealed;
    setEchoMode(revealed ? QLineEdit::Normal : QLineEdit::Password);
    refreshIcon();
}

void SecretLineEdit::refreshIcon()
{
    // 图标表示"点击后的动作"：遮蔽时显示睁眼（点击显示），明文时显示闭眼（点击隐藏）
    m_toggleAction->setIcon(themedIcon(m_revealed ? QStringLiteral("eye_off") : QStringLiteral("eye"),
                                       palette().color(QPalette::PlaceholderText), 16));
    m_toggleAction->setToolTip(m_revealed ? tr("Hide") : tr("Show"));
}

void SecretLineEdit::changeEvent(QEvent* event)
{
    QLineEdit::changeEvent(event);
    // 切换 light / gray / dark 主题时调色板变化，图标要跟着换色
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) refreshIcon();
}
