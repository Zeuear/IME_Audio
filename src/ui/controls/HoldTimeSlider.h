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
    void setValue(int ms); 

signals:
    void valueChanged(int ms);

protected:
    void changeEvent(QEvent* event) override;

private:
    void setupUi();
    void retranslate();
    void applyAccent();   // 按当前主题的高亮色刷新滑块与档位配色
    void syncPresets(int ms);

    struct Preset { int ms; QPushButton* button; };

    QSlider* m_slider = nullptr;
    QLabel* m_valueLabel = nullptr;
    QList<Preset> m_presets;
};
