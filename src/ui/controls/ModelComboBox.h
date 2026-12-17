#pragma once
#include <QComboBox>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <functional>

class OllamaClient;

// @brief 模型下拉框：每一项右侧（含收起状态）画出已下载 / 下载按钮 / 下载进度，未下载的项文字变灰。
//        模型名取 itemData（字符串），没有则取 itemText；状态只靠绘制，不改项文字。
class ModelComboBox : public QComboBox
{
    Q_OBJECT
public:
    struct Badge {
        enum class State { None, Installed, Missing, Busy };
        State state = State::None;
        QString text;   // 图标左侧的文字：体积或百分比
    };

    explicit ModelComboBox(QWidget* parent = nullptr);

    void setClient(OllamaClient* client);
    void setActive(bool active);
    void setInstalled(const QStringList& models);
    // 非 Ollama 的下拉框自己提供状态并处理 downloadRequested
    void setBadgeProvider(std::function<Badge(const QString&)> provider);
    void refreshBadges();

    // 未检测到服务、或不是 Ollama 引擎时为 None：此时无法知道下没下载
    Badge badgeFor(const QString& model) const;
    void requestDownload(const QString& model);

    void showPopup() override;

signals:
    void downloadRequested(const QString& model);
    void modelInstalled(const QString& name);
    void errorOccurred(const QString& title, const QString& cause);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    QRect editField() const;
    bool handleIconClick(const QString& model);

    std::function<Badge(const QString&)> m_provider;
    OllamaClient* m_client = nullptr;
    bool m_active = false;
    bool m_running = false;
    bool m_swallowRelease = false;
    QStringList m_installed;
    QHash<QString, int> m_pulling;   // 模型名 → 百分比，-1 表示还不知道
    QSet<QString> m_ownPulls;        // 只有发起下载的控件报错
};
