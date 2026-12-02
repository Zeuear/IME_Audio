#pragma once
#include <QLineEdit>

class QAction;

// @brief 密钥输入框：默认以圆点遮蔽，右侧眼睛图标可临时显示明文；图标按主题文字色重着色。
class SecretLineEdit : public QLineEdit
{
    Q_OBJECT
public:
    explicit SecretLineEdit(QWidget* parent = nullptr);

protected:
    void changeEvent(QEvent* event) override;

private:
    void setRevealed(bool revealed);
    void refreshIcon();

    QAction* m_toggleAction = nullptr;
    bool m_revealed = false;
};
