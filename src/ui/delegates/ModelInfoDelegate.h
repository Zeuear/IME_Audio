#pragma once
#include <QColor>
#include <QPalette>
#include <QPersistentModelIndex>
#include <QStyledItemDelegate>
#include "ui/models/ModelDownloadTracker.h"

// @brief
// 模型列表的行绘制：单选圈 + 名称/语言 + 准确度/速度信号格 + 特性标签。
// 表头与行共用 columns() 的列划分，保证对齐。
// 已安装的行被悬停时，只有最右的特性列做滑动：标签向左滑出、垃圾桶按钮从右侧滑入，
// 其余列不动，所以和表头始终对齐。滑动进度由列表控件驱动（setSlide），delegate 只负责按进度绘制。
class ModelInfoDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    struct Columns {
        QRect radio;
        QRect name;
        QRect accuracy;
        QRect speed;
        QRect features;
    };

    enum class Action { None, Cancel, Retry, Uninstall };

    using QStyledItemDelegate::QStyledItemDelegate;

    static Columns columns(const QRect& row);
    static QRect actionRect(const QRect& row);
    // 下载中点操作区是取消，失败后点操作区是重试；解压中不能取消。
    // 没有下载任务且模型已安装时，操作区是卸载（按钮是否已滑出由调用方判断）；其余情况那一格不是按钮
    static Action actionAt(const QRect& row, const QPoint& pos, ModelDownloadTracker::State state,
                           bool installed = false);
    // 特性列内容左移的像素数：0 = 标签完整可见，featuresWidth = 按钮占满整列
    static int slideOffset(int featuresWidth, qreal progress);
    static QColor uninstallIconColor(const QPalette& pal, bool hovered);
    static void drawBars(QPainter* p, const QRect& area, int level, const QPalette& pal);

    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& index) const override;
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& index) const override;
    // 滑动状态：同一时刻只有一行滑出。row 无效或 progress 为 0 表示没有行滑出
    void setSlide(const QPersistentModelIndex& row, qreal progress, bool buttonHovered);
    qreal slideProgressOf(const QModelIndex& index) const;

    bool helpEvent(QHelpEvent* e, QAbstractItemView* view, const QStyleOptionViewItem& opt,
                   const QModelIndex& index) override;

private:
    QPersistentModelIndex m_slideRow;
    qreal m_slideProgress = 0.0;
    bool m_buttonHovered = false;
};
