#pragma once

#include <QColor>
#include <QPointF>
#include <QRect>
#include <QSize>
#include <QWidget>

#include "ui/format/CaptionPlacement.h"

// @brief 实时字幕位置选择器：画一块按真实屏幕比例缩小的缩略屏幕，里面有一条字幕条，按住拖动就能把字幕放到屏幕上的任意位置。
// 拖动时靠近 左/中/右、上/中/下 会吸附（按住 Alt 关闭吸附）；拖动期间发 previewRequested，外部据此在真实屏幕上画示例字幕。
// 位置是比例坐标，含义见 CaptionPlacement.h。
class CaptionPositionPicker : public QWidget {
    Q_OBJECT
    // 输入框底色：由主题 QSS 设置（qproperty-fieldColor），和 QLineEdit/QSpinBox 同色；不设置时退回 palette Base
    Q_PROPERTY(QColor fieldColor READ fieldColor WRITE setFieldColor)
public:
    explicit CaptionPositionPicker(QWidget* parent = nullptr);

    // 不发信号：给「配置 → 控件」回填用
    void setPlacement(const QPointF& placement);
    QPointF placement() const { return m_placement; }
    QColor fieldColor() const { return m_fieldColor; }
    void setFieldColor(const QColor& c) { m_fieldColor = c; update(); }
    // 缩略屏幕代表的屏幕可用区域；不设置时取本控件所在的屏幕
    void setScreenGeometry(const QRect& geo);
    QRect screenGeometry() const;
    bool isDragging() const { return m_dragging; }
    // 当前拖动吸附到了哪些位置（画对齐线用；不在拖动时都是 None）
    CaptionPlacement::SnapResult snapGuides() const { return { m_placement, m_snapX, m_snapY }; }

    // 纯几何，不依赖绘制，便于测试
    QRectF screenRect() const;                          // 缩略屏幕在控件里的矩形（保持屏幕宽高比）
    // 某个位置下字幕条（把手）在控件里的矩形。把手画得比真实字幕卡片大，好抓；
    // 真实屏幕上的示例大小另由 CaptionPreview 决定，两者互不影响
    QRectF barRectFor(const QPointF& placement) const;
    QRectF barRect() const { return barRectFor(m_placement); }

    // 缩略屏幕按真实屏幕比例，高度由宽度推出。不用 heightForWidth：设置页放在 QTabWidget 里，
    // QStackedWidget 不传递 heightForWidth，页面高度不会跟着长；所以控件自己在宽度变化时固定高度
    int idealHeight(int width) const;
    QSize sizeHint() const override;
    // 最小宽度要小：它在网格里和旁边的 SpinBox 同列，最小宽度一大就会把这一列撑宽，两列不再等宽
    QSize minimumSizeHint() const override { return QSize(72, 40); }

signals:
    // 拖完松手、方向键移动后发：位置已经确定，该写进配置
    void placementChosen(const QPointF& placement);
    // 拖动期间持续发：外部据此在真实屏幕上画示例字幕；松手、取消、隐藏、禁用时发 previewEnded
    void previewRequested(const QPointF& placement);
    void previewEnded();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    QColor m_fieldColor;
    void fitHeight();
    double scale() const;                       // 缩略图像素 / 真实屏幕像素
    QSize handleSize() const;                   // 把手的大小，换算成真实屏幕像素（和 CaptionPlacement 用同一套坐标）
    void paintHandle(QPainter& p, const QRectF& r) const;
    QPointF toScreenPoint(const QPointF& widgetPos) const;
    void dragTo(const QPointF& widgetPos, bool snapEnabled);
    void finishDrag(bool commit);
    void nudge(int dx, int dy);
    void updateCursor(const QPointF& pos);

    QPointF m_placement = CaptionPlacement::defaultPlacement();
    QPointF m_before;                           // 起拖前的位置，Esc 取消时恢复
    QRect m_geoOverride;
    bool m_dragging = false;
    QPointF m_grabOffset;                       // 按下点相对字幕条中心的偏移（widget 坐标）
    CaptionPlacement::SnapX m_snapX = CaptionPlacement::SnapX::None;
    CaptionPlacement::SnapY m_snapY = CaptionPlacement::SnapY::None;
};
