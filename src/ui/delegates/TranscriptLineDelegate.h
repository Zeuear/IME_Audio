#pragma once
#include <QStyledItemDelegate>

class QListView;

class TranscriptLineDelegate : public QStyledItemDelegate
{
public:
    explicit TranscriptLineDelegate(QListView* view);

    void setShowTime(bool show) { m_showTime = show; }
    // 上下：同一句原文在上、译文在下；否则左右两栏
    void setStacked(bool stacked) { m_stacked = stacked; }
    void setShowVoice(bool show) { m_showVoice = show; }

    // 点在行内哪个区域
    enum class Hit { None, Gutter, Original, Translation };
    Hit hitTest(const QRect& row, const QPoint& pos, const QModelIndex& index) const;
    // 原文 / 译文的矩形
    QRect sideRect(const QRect& row, bool translation, const QModelIndex& index) const {
        return translation ? translationRect(row, index) : originalRect(row, index);
    }
    int dividerX(int viewportWidth) const;

    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& index) const override;
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& index) const override;

private:
    // 文字区先扣掉左侧选行栏，再平分成原文、译文两栏
    QRect gutterRect(const QRect& row) const;
    QRect textRect(const QRect& row) const;
    QRect columnRect(const QRect& row, bool right) const;
    QRect originalRect(const QRect& row, const QModelIndex& index) const;
    QRect translationRect(const QRect& row, const QModelIndex& index) const;
    int textHeight(int width, const QString& text) const;

    QListView* m_view;
    bool m_showTime = false;
    int padY() const;
    bool m_stacked = false;
    bool m_showVoice = false;
};
