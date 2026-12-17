#include "AudioPresetWidget.h"

#include "services/call/CallSceneController.h"
#include "utils/SystemAudioInput.h"

#include <QAudioDevice>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QMediaDevices>
#include <QPushButton>

namespace {

constexpr AudioPreset kPresets[] = { AudioPreset::Normal, AudioPreset::Cable, AudioPreset::Voicemeeter };

QStringList names(const QList<QAudioDevice>& devices)
{
    QStringList result;
    for (const QAudioDevice& d : devices) result << d.description();
    return result;
}

QString idOf(const QList<QAudioDevice>& devices, const QString& name)
{
    for (const QAudioDevice& d : devices) {
        if (d.description() == name) return QString::fromUtf8(d.id());
    }
    return {};
}

// 设备名括号里是驱动名，卡片上放不下也用不着
QString shortName(const QString& name)
{
    return name.section(QLatin1String(" ("), 0, 0);
}

}

AudioPresetWidget::AudioPresetWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
    retranslateUi();
}

void AudioPresetWidget::setupUi()
{
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    const char* segments[] = { "first", "mid", "last" };
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        auto* button = new QPushButton(this);
        button->setCheckable(true);
        button->setProperty("segment", QString::fromLatin1(segments[i]));
        connect(button, &QPushButton::clicked, this, [this, i]() { apply(kPresets[i]); });
        row->addWidget(button);
        m_buttons[i] = button;
    }
    row->addStretch(1);

    auto* devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioInputsChanged, this, &AudioPresetWidget::refresh);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, &AudioPresetWidget::refresh);
}

void AudioPresetWidget::setServices(CallSceneController* callScene, QComboBox* microphoneCombo, QComboBox* outputCombo)
{
    m_output = outputCombo;
    m_callScene = callScene;
    m_microphone = microphoneCombo;
    connect(m_callScene, &CallSceneController::sceneChanged, this, &AudioPresetWidget::refresh);
    refresh();
}

void AudioPresetWidget::retranslateUi()
{
    m_buttons[0]->setText(tr("Normal"));
    m_buttons[1]->setText(tr("Headphones + CABLE"));
    m_buttons[2]->setText(tr("Voicemeeter"));
    refresh();
}

AudioPresetDevices AudioPresetWidget::resolve(AudioPreset preset) const
{
    return resolveAudioPreset(preset, names(QMediaDevices::audioOutputs()), names(QMediaDevices::audioInputs()),
                              m_microphone ? m_microphone->currentText() : QString());
}

void AudioPresetWidget::refresh()
{
    const QString when[] = {
        tr("For: calls in your own voice, music, videos.\nThe other side hears your microphone."),
        tr("For: calls with translation.\nThe other side hears only the translation read aloud, not your voice. "
           "Translation turns on. Needs VB-CABLE and a downloaded voice."),
        tr("For: stereo mixing.\nSound goes through Voicemeeter, which must be running."),
    };
    const QString output = QMediaDevices::defaultAudioOutput().description();
    const QString input = QMediaDevices::defaultAudioInput().description();
    const bool inCall = m_callScene && m_callScene->scene() != CallScene::Daily;
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const AudioPreset preset = kPresets[i];
        const AudioPresetDevices d = resolve(preset);
        const bool available = !d.output.isEmpty() && !d.input.isEmpty();
        m_buttons[i]->setToolTip(when[i] + QLatin1String("\n\n") + (available
            ? tr("Output: %1\nInput: %2").arg(shortName(d.output), shortName(d.input))
            : tr("Device not found")));
        bool checked = false;
        if (preset == AudioPreset::Cable)
            checked = inCall;
        else if (available && !inCall && output == d.output)
            // 普通预设接受任何真实麦克风，否则用户用另一个麦克风时一个都不亮
            checked = preset == AudioPreset::Normal ? !isVirtualCableDevice(input) : input == d.input;
        m_buttons[i]->setChecked(checked);
    }
}

void AudioPresetWidget::apply(AudioPreset preset)
{
    const QString title = QStringLiteral("无法应用声音预设");
    const AudioPresetDevices d = resolve(preset);
    if (d.output.isEmpty() || d.input.isEmpty()) {
        emit errorOccurred(title, preset == AudioPreset::Voicemeeter
            ? QStringLiteral("没有找到 Voicemeeter 的播放或录音设备，请确认已安装并在系统声音设置里启用")
            : QStringLiteral("没有找到所需的设备，请检查耳机、麦克风或 VB-CABLE 是否已连接并启用"));
        refresh();
        return;
    }

    // 通话场景下听写仍要录真实麦克风
    if (preset == AudioPreset::Cable && m_microphone) {
        const int index = m_microphone->findText(resolve(AudioPreset::Normal).input);
        if (index >= 0) m_microphone->setCurrentIndex(index);
    }

    bool ok = true;
    if (preset == AudioPreset::Cable) {
        // 录音设备由通话场景切换，退出时也由它还原
        emit sceneRequested(CallScene::TranslationOnly);
        if (!m_callScene || m_callScene->scene() != CallScene::TranslationOnly) {
            refresh();
            return;
        }
    } else {
        // 先退出通话场景，否则它的还原会盖掉下面选的录音设备
        emit sceneRequested(CallScene::Daily);
        ok = SystemAudioInput::setAll(idOf(QMediaDevices::audioInputs(), d.input));
    }
    ok = SystemAudioInput::setAll(idOf(QMediaDevices::audioOutputs(), d.output)) && ok;
    if (!ok) emit errorOccurred(title, QStringLiteral("无法修改系统默认声音设备"));
    else if (preset != AudioPreset::Cable) selectAppDevices(preset, d);
    refresh();
}

void AudioPresetWidget::selectAppDevices(AudioPreset preset, const AudioPresetDevices& devices)
{
    const bool normal = preset == AudioPreset::Normal;
    if (m_microphone && (!normal || isVirtualCableDevice(m_microphone->currentText()))) {
        const int index = m_microphone->findText(devices.input);
        if (index >= 0) m_microphone->setCurrentIndex(index);
    }
    if (m_output && (!normal || isVirtualCableDevice(m_output->currentData().toString()))) {
        const int index = normal ? 0 : m_output->findData(devices.output);
        if (index < 0) return;
        m_output->setCurrentIndex(index);
        emit m_output->activated(index);   // 朗读设备只在 activated 时保存
    }
}

void AudioPresetWidget::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) retranslateUi();
    QWidget::changeEvent(event);
}

void AudioPresetWidget::showEvent(QShowEvent* event)
{
    refresh();
    QWidget::showEvent(event);
}
