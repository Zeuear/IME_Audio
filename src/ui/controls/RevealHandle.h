#pragma once
#include <QAbstractButton>
#include <QVariantAnimation>

// @brief 平时看不见、鼠标移上来才浮出的箭头把手；checked 表示面板已展开，此时常显并朝下
class RevealHandle : public QAbstractButton {
    Q_OBJECT
public:
    explicit RevealHandle(QWidget* parent = nullptr);

    QSize sizeHint() const override { return { 80, 24 }; }

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void animateTo(qreal target);

    QVariantAnimation m_anim;
    qreal m_shown = 0.0;
};
