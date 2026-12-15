#pragma once
#include <QObject>
#include <QString>

class QAudioSink;
class QAudioSource;

enum class CallScene { Daily, TranslationOnly, VoiceAndTranslation };

// @brief
// 通话场景：把系统默认麦克风切到虚拟声卡，需要时把真实麦克风转发进去；回到日常时还原。
class CallSceneController : public QObject {
    Q_OBJECT
public:
    // 构造时还原上次异常退出留下的系统默认设备
    explicit CallSceneController(QObject* parent = nullptr);
    ~CallSceneController() override;

    static bool supported();

    CallScene scene() const { return m_scene; }
    // 通话场景下的真实麦克风与虚拟声卡播放端；日常场景为空
    QString microphone() const { return m_microphone; }
    QString playbackDevice() const { return m_playback; }

    // microphoneSetting 是基础设置里选的录音设备；失败时停在日常场景并发 errorOccurred
    bool setScene(CallScene scene, const QString& microphoneSetting);

signals:
    void sceneChanged(CallScene scene);
    void errorOccurred(const QString& title, const QString& cause = {});

private:
    bool enter(CallScene scene, const QString& microphoneSetting);
    bool startPassthrough();
    void stopPassthrough();
    void leave();
    void restoreSystemInput();
    void onDevicesChanged();

    CallScene m_scene = CallScene::Daily;
    QString m_microphone;
    QString m_playback;
    QString m_capture;
    QAudioSource* m_source = nullptr;
    QAudioSink* m_sink = nullptr;
};
