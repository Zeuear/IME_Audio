#include "CallSceneController.h"
#include "VirtualCable.h"
#include "config/AppConfig.h"
#include "config/ConfigManager.h"
#include "utils/Logger.h"
#include "utils/SystemAudioInput.h"

#include <QAudioDevice>
#include <QAudioSink>
#include <QAudioSource>
#include <QCoreApplication>
#include <QMediaDevices>
#include <QSettings>

namespace {

QStringList names(const QList<QAudioDevice>& devices)
{
    QStringList result;
    for (const QAudioDevice& d : devices) result << d.description();
    return result;
}

QAudioDevice byName(const QList<QAudioDevice>& devices, const QString& name)
{
    for (const QAudioDevice& d : devices) {
        if (d.description() == name) return d;
    }
    return {};
}

}

CallSceneController::CallSceneController(QObject* parent) : QObject(parent)
{
    restoreSystemInput();
    auto* devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioInputsChanged, this, &CallSceneController::onDevicesChanged);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, &CallSceneController::onDevicesChanged);
    // 走 setScene 让界面一并还原翻译、连续识别开关
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() { setScene(CallScene::Daily, {}); });
}

CallSceneController::~CallSceneController()
{
    leave();
}

bool CallSceneController::supported()
{
    return SystemAudioInput::supported();
}

bool CallSceneController::setScene(CallScene scene, const QString& microphoneSetting)
{
    if (scene == m_scene) return true;
    bool ok = true;
    if (scene == CallScene::Daily) leave();
    else if (!(ok = enter(scene, microphoneSetting))) leave();
    emit sceneChanged(m_scene);
    return ok;
}

bool CallSceneController::enter(CallScene scene, const QString& microphoneSetting)
{
    const QString title = QStringLiteral("无法切换通话场景");
    const auto inputs = QMediaDevices::audioInputs();
    const auto outputs = QMediaDevices::audioOutputs();
    const VirtualCable cable = findVirtualCable(names(outputs), names(inputs));
    if (!cable.isValid()) {
        emit errorOccurred(title, QStringLiteral("没有找到虚拟声卡，请先安装 VB-CABLE（vb-audio.com/Cable）"));
        return false;
    }

    // 在两个通话场景之间切换时，系统默认已经是虚拟声卡，沿用原来记下的麦克风
    if (m_scene == CallScene::Daily) {
        QString microphone = microphoneSetting;
        if (microphone.isEmpty() || microphone == AudioConfig::kDefaultDeviceName
            || byName(inputs, microphone).isNull())
            microphone = QMediaDevices::defaultAudioInput().description();
        if (microphone.isEmpty() || isVirtualCableDevice(microphone)) {
            emit errorOccurred(title, QStringLiteral("请在基础设置的录音设备里选择真实麦克风"));
            return false;
        }
        m_microphone = microphone;

        const SystemAudioInput::Defaults saved = SystemAudioInput::current();
        const QString id = QString::fromUtf8(byName(inputs, cable.capture).id());
        // 先落盘再切换：中途崩溃时下次启动能还原
        QSettings s(ConfigManager::configFilePath(), QSettings::IniFormat);
        s.beginGroup("call");
        s.setValue("cable", id);
        s.setValue("console", saved.console);
        s.setValue("multimedia", saved.multimedia);
        s.setValue("communications", saved.communications);
        s.sync();
        if (!SystemAudioInput::setAll(id)) {
            emit errorOccurred(title, QStringLiteral("无法修改系统默认麦克风"));
            return false;
        }
    }
    m_playback = cable.playback;
    m_capture = cable.capture;
    m_scene = scene;

    stopPassthrough();
    if (scene == CallScene::VoiceAndTranslation && !startPassthrough()) {
        emit errorOccurred(title, QStringLiteral("无法把麦克风声音转发到虚拟声卡"));
        return false;
    }
    LOG_INFO(QString("Call scene | scene=%1 mic='%2' cable='%3'").arg(int(scene)).arg(m_microphone, m_playback));
    return true;
}

bool CallSceneController::startPassthrough()
{
    const QAudioDevice input = byName(QMediaDevices::audioInputs(), m_microphone);
    const QAudioDevice output = byName(QMediaDevices::audioOutputs(), m_playback);
    if (input.isNull() || output.isNull()) return false;

    // 两端用同一种格式直接对接，不做转换
    QAudioFormat format = input.preferredFormat();
    if (!output.isFormatSupported(format)) format = output.preferredFormat();
    if (!input.isFormatSupported(format)) return false;

    m_sink = new QAudioSink(output, format, this);
    m_source = new QAudioSource(input, format, this);
    // 缓冲越小延迟越低，100 ms 足够避免断续
    const auto buffer = static_cast<qsizetype>(format.bytesForDuration(100 * 1000));
    m_sink->setBufferSize(buffer);
    m_source->setBufferSize(buffer);
    QIODevice* target = m_sink->start();
    if (!target || m_sink->error() != QAudio::NoError) return false;
    m_source->start(target);
    return m_source->error() == QAudio::NoError;
}

void CallSceneController::stopPassthrough()
{
    delete m_source;
    m_source = nullptr;
    delete m_sink;
    m_sink = nullptr;
}

void CallSceneController::leave()
{
    stopPassthrough();
    restoreSystemInput();
    m_scene = CallScene::Daily;
    m_microphone.clear();
    m_playback.clear();
    m_capture.clear();
}

void CallSceneController::restoreSystemInput()
{
    QSettings s(ConfigManager::configFilePath(), QSettings::IniFormat);
    s.beginGroup("call");
    const QString cable = s.value("cable").toString();
    if (cable.isEmpty()) return;
    SystemAudioInput::restore({ s.value("console").toString(), s.value("multimedia").toString(),
                                s.value("communications").toString() }, cable);
    s.remove("");
}

void CallSceneController::onDevicesChanged()
{
    if (m_scene == CallScene::Daily) return;
    const QStringList inputs = names(QMediaDevices::audioInputs());
    if (inputs.contains(m_microphone) && inputs.contains(m_capture)
        && names(QMediaDevices::audioOutputs()).contains(m_playback))
        return;
    setScene(CallScene::Daily, {});
    emit errorOccurred(QStringLiteral("通话场景已退出"), QStringLiteral("麦克风或虚拟声卡已断开"));
}
