#pragma once

#include <QPointF>
#include <QRect>
#include <QString>
#include <QWidget>

// @brief 字幕位置的真实屏幕预览：在位置选择器里拖动字幕条时，在对应的屏幕位置临时画一条示例字幕。
// 不抢焦点、不挡鼠标（点击穿透），只用来让用户看到「选这里字幕会出现在哪、多大」。
class CaptionPreview : public QWidget {
    Q_OBJECT
public:
    explicit CaptionPreview(QWidget* parent = nullptr);

    void setFontSize(int pt);
    // screenGeometry：要显示在哪块屏幕的可用区域；placement：比例坐标，含义见 CaptionPlacement.h
    void showAt(const QRect& screenGeometry, const QPointF& placement);
    QSize cardSize() const { return m_card; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void relayout();

    int m_fontPt = 12;
    QSize m_card{ 220, 60 };
};
