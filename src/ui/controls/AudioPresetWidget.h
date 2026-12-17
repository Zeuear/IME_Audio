#pragma once
#include <QWidget>
#include <array>

#include "services/call/CallSceneController.h"
#include "services/call/VirtualCable.h"

class QComboBox;
class QPushButton;

// @brief 系统默认播放/录音设备的一键预设；耳机 + CABLE 同时进入“只发译文”通话场景
class AudioPresetWidget : public QWidget {
    Q_OBJECT
public:
    explicit AudioPresetWidget(QWidget* parent = nullptr);

    void setServices(CallSceneController* callScene, QComboBox* microphoneCombo, QComboBox* outputCombo);

signals:
    void sceneRequested(CallScene scene);
    void errorOccurred(const QString& title, const QString& cause = {});

protected:
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void setupUi();
    void retranslateUi();
    void refresh();
    void selectAppDevices(AudioPreset preset, const AudioPresetDevices& devices);
    void apply(AudioPreset preset);
    AudioPresetDevices resolve(AudioPreset preset) const;

    std::array<QPushButton*, 3> m_buttons{};
    CallSceneController* m_callScene = nullptr;
    QComboBox* m_microphone = nullptr;
    QComboBox* m_output = nullptr;
};
