#pragma once
#include "ui/models/ModelInfoModel.h"
#include <QPersistentModelIndex>
#include <QWidget>

class ModelInfoDelegate;
class QListView;
class QTimer;
class QVariantAnimation;

class ModelListWidget : public QWidget {
    Q_OBJECT
public:
    explicit ModelListWidget(QWidget* parent = nullptr);

    void setLanguage(const QString& language);
    void setGpuMode(bool gpuMode);
    bool setCurrentModel(const QString& displayName);
    QString currentModel() const;
    void refreshInstalled();
    void setDownloadTracker(ModelDownloadTracker* tracker);

signals:
    void modelActivated(const QString& displayName);
    void cancelRequested(const QString& repoId);
    void retryRequested(const QString& repoId);
    void uninstallRequested(const QString& repoId);

protected:
    void changeEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setupUi();
    void retranslateUi();
    void fitHeight();
    void onHeaderSortClicked(ModelInfoModel::SortKey key);
    void applySort();

    void onViewportMouseMoved(const QPoint& pos);
    void onSlideValueChanged(const QVariant& value);
    void beginSlideOut();
    void beginSlideBack();
    void resetSlide();
    bool isSlideFullyOut(const QModelIndex& index) const;
    void applySlideToDelegate(qreal progress);

    ModelInfoModel* m_model = nullptr;
    ModelInfoDelegate* m_delegate = nullptr;
    QVariantAnimation* m_slideAnim = nullptr;
    QTimer* m_hoverTimer = nullptr;
    QPersistentModelIndex m_hoverRow;  
    QPersistentModelIndex m_slideRow;   
    bool m_buttonHot = false;
    ModelDownloadTracker* m_tracker = nullptr;
    QWidget* m_header = nullptr;
    QListView* m_list = nullptr;

    // 默认按准确度从高到低
    static constexpr ModelInfoModel::SortKey kDefaultSortKey = ModelInfoModel::SortKey::Accuracy;
    ModelInfoModel::SortKey m_sortKey = kDefaultSortKey;
    Qt::SortOrder m_sortOrder = Qt::DescendingOrder;
};
