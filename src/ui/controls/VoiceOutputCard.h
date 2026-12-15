#pragma once
#include <QByteArray>
#include <QFrame>
#include <QList>
#include <vector>

class AnimatedCheckBox;
class QAudioSink;
class QBuffer;
class QComboBox;
class QDoubleSpinBox;
class QGridLayout;
class QLineEdit;
class QLabel;
class QNetworkAccessManager;
class QPushButton;
class QSpinBox;
class SherpaTtsEngine;
class TtsVoiceInstaller;

// @brief
// AI 增强页的"语音输出"卡片：按语言选音色，把听写译文或试听文字读到指定的播放设备。
// 设备选虚拟声卡的输入端（如 CABLE Input）时，通话对方就能听到。
class VoiceOutputCard : public QFrame {
    Q_OBJECT
public:
    explicit VoiceOutputCard(QWidget* parent = nullptr);

    // 读取已保存的选择；须在配置文件路径确定之后调用
    // deviceCombo 是基础设置里的"输出设备"下拉框
    void setServices(QNetworkAccessManager* networkManager, QComboBox* deviceCombo);

    // 通话场景的播放端；非空时覆盖用户选的设备，且不看朗读开关
    void setCallDevice(const QString& name);
    bool isVoiceReady() const;

    // 供外部与其它卡片对齐列宽
    QGridLayout* grid() const { return m_grid; }
    // 音色语言选"跟随目标语言"时按它挑音色
    void setTargetLanguage(const QString& code);

    // 译文与原文相同说明翻译没做成，不读（原文配译语音色只会读成噪音）
    void speakTranslation(const QString& source, const QString& translation);

signals:
    void errorOccurred(const QString& title, const QString& cause = {});

protected:
    void changeEvent(QEvent* event) override;

private:
    void setupUi();
    void retranslateUi();
    void loadSettings();
    void saveSettings() const;

    void fillVoices();
    QString voiceLanguage() const;
    void refreshDevices();
    void updateVoiceState();
    int currentVoiceIndex() const;

    void speak(const QString& text);
    void stop();
    void onSynthesized(const std::vector<float>& samples, int sampleRate, int speakerCount);
    void playNext();
    void releaseSink();
    void fail(const QString& cause);

    SherpaTtsEngine* m_engine = nullptr;
    TtsVoiceInstaller* m_installer = nullptr;

    QGridLayout* m_grid = nullptr;
    QString m_targetLanguage;
    QString m_callDevice;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_engineLabel = nullptr;
    QComboBox* m_engineCombo = nullptr;
    QLabel* m_languageLabel = nullptr;
    QLabel* m_voiceLabel = nullptr;
    QLabel* m_speakerLabel = nullptr;
    QLabel* m_speedLabel = nullptr;
    QLabel* m_hintLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QComboBox* m_language = nullptr;
    QComboBox* m_voice = nullptr;
    QSpinBox* m_speaker = nullptr;
    QDoubleSpinBox* m_speed = nullptr;
    QComboBox* m_device = nullptr;
    QPushButton* m_downloadBtn = nullptr;
    QPushButton* m_speakBtn = nullptr;
    QPushButton* m_stopBtn = nullptr;
    QLineEdit* m_text = nullptr;
    AnimatedCheckBox* m_autoCheck = nullptr;

    struct Audio {
        std::vector<float> samples;
        int sampleRate = 0;
    };
    QList<Audio> m_playQueue;
    QAudioSink* m_sink = nullptr;
    QBuffer* m_buffer = nullptr;
    bool m_loading = false;
};
