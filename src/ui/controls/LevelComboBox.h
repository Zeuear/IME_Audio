#pragma once
#include <QComboBox>
#include <QTimer>
#include <memory>

class QAudioSource;
class QIODevice;

// @brief 录音设备下拉框：右侧实时画出当前所选设备的音量波形，只在可见时占用设备
class LevelComboBox : public QComboBox {
    Q_OBJECT
public:
    explicit LevelComboBox(QWidget* parent = nullptr);
    ~LevelComboBox() override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void tick();
    void close();

    QTimer m_timer;
    QString m_openedFor;
    std::unique_ptr<QAudioSource> m_source;
    QIODevice* m_io = nullptr;
    QByteArrayList m_deviceIds;
    float m_level = 0;
};
