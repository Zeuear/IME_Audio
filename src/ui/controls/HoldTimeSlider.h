#pragma once
#include <QList>
#include <QWidget>

class QLabel;
class QPushButton;
class QSlider;

// @brief 长按时间选择：滑块 + 当前毫秒数 + 常用档位按钮（0.5 / 1 / 2 / 3 秒）
class HoldTimeSlider : public QWidget
{
    Q_OBJECT
public:
    explicit HoldTimeSlider(QWidget* parent = nullptr);

    int value() const;
    void setValue(int ms);   // 不会触发 valueChanged 之外的副作用；超出范围按边界取

signals:
    void valueChanged(int ms);

protected:
    void changeEvent(QEvent* event) override;

private:
    void setupUi();
    void retranslate();
    void syncPresets(int ms);

    struct Preset { int ms; QPushButton* button; };

    QSlider* m_slider = nullptr;
    QLabel* m_valueLabel = nullptr;
    QLabel* m_minLabel = nullptr;
    QLabel* m_maxLabel = nullptr;
    QList<Preset> m_presets;
};
