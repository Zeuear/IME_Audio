#include "VoiceOutputCard.h"
#include "config/ConfigManager.h"
#include "services/tts/PcmConvert.h"
#include "services/tts/SherpaTtsEngine.h"
#include "services/tts/TtsVoiceInstaller.h"
#include "ui/controls/AnimatedCheckbox.h"
#include "utils/Logger.h"

#include <QAudioDevice>
#include <QAudioSink>
#include <QBuffer>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaDevices>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>

VoiceOutputCard::VoiceOutputCard(QWidget* parent) : QFrame(parent)
{
    setupUi();
}

void VoiceOutputCard::setupUi()
{
    // 边距和间距与 MainWin.ui 里的其它卡片一致
    m_grid = new QGridLayout(this);
    m_grid->setContentsMargins(15, 12, 15, 12);
    m_grid->setHorizontalSpacing(15);
    m_grid->setVerticalSpacing(10);
    m_grid->setColumnStretch(1, 1);
    m_grid->setColumnStretch(3, 1);

    m_titleLabel = new QLabel(this);
    QFont bold = m_titleLabel->font();
    bold.setBold(true);
    m_titleLabel->setFont(bold);
    m_autoCheck = new AnimatedCheckBox(this);

    m_engineLabel = new QLabel(this);
    m_languageLabel = new QLabel(this);
    m_voiceLabel = new QLabel(this);
    m_speakerLabel = new QLabel(this);
    m_speedLabel = new QLabel(this);

    m_engineCombo = new QComboBox(this);
    m_engineCombo->addItem(QString());
    m_language = new QComboBox(this);
    m_language->setObjectName(QStringLiteral("tts_language_combo"));
    m_language->addItem(QString(), QStringLiteral("auto"));
    for (const TtsVoice& v : TtsVoices::all()) {
        if (m_language->findData(v.language) < 0)
            m_language->addItem(TtsVoices::languageName(v.language), v.language);
    }
    m_voice = new QComboBox(this);
    m_voice->setObjectName(QStringLiteral("tts_voice_combo"));
    m_downloadBtn = new QPushButton(this);
    auto* voiceRow = new QHBoxLayout;
    voiceRow->addWidget(m_voice, 1);
    voiceRow->addWidget(m_downloadBtn);

    m_speaker = new QSpinBox(this);
    m_speed = new QDoubleSpinBox(this);
    m_speed->setRange(0.5, 2.0);
    m_speed->setSingleStep(0.1);
    m_speed->setValue(1.0);
    m_text = new QLineEdit(this);
    m_speakBtn = new QPushButton(this);
    m_stopBtn = new QPushButton(this);
    auto* tryRow = new QHBoxLayout;
    tryRow->addWidget(m_text, 1);
    tryRow->addWidget(m_speakBtn);
    tryRow->addWidget(m_stopBtn);

    m_hintLabel = new QLabel(this);
    m_hintLabel->setWordWrap(true);
    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);

    m_grid->addWidget(m_titleLabel, 0, 0);
    m_grid->addWidget(m_autoCheck, 0, 1, Qt::AlignLeft | Qt::AlignVCenter);
    m_grid->addWidget(m_engineLabel, 1, 0);
    m_grid->addWidget(m_engineCombo, 1, 1);
    m_grid->addWidget(m_languageLabel, 1, 2);
    m_grid->addWidget(m_language, 1, 3);
    m_grid->addWidget(m_voiceLabel, 2, 0);
    m_grid->addLayout(voiceRow, 2, 1);
    m_grid->addWidget(m_speakerLabel, 2, 2);
    m_grid->addWidget(m_speaker, 2, 3);
    m_grid->addWidget(m_speedLabel, 3, 0);
    m_grid->addWidget(m_speed, 3, 1);
    m_grid->addLayout(tryRow, 4, 0, 1, 4);
    m_grid->addWidget(m_hintLabel, 5, 0, 1, 4);
    m_grid->addWidget(m_statusLabel, 6, 0, 1, 4);

    fillVoices();
    retranslateUi();
}

void VoiceOutputCard::setServices(QNetworkAccessManager* networkManager, QComboBox* deviceCombo)
{
    m_device = deviceCombo;
    refreshDevices();
    m_engine = new SherpaTtsEngine(this);
    m_installer = new TtsVoiceInstaller(networkManager, this);
    loadSettings();

    connect(m_engine, &SherpaTtsEngine::synthesized, this, &VoiceOutputCard::onSynthesized);
    connect(m_engine, &SherpaTtsEngine::failed, this, &VoiceOutputCard::fail);
    connect(m_installer, &TtsVoiceInstaller::progress, this, [this](int percent) {
        m_statusLabel->setText(percent < 0 ? tr("Extracting...") : tr("Downloading %1%").arg(percent));
    });
    connect(m_installer, &TtsVoiceInstaller::finished, this,
            [this](const QString&, bool ok, const QString& cause) {
                updateVoiceState();
                if (!ok) emit errorOccurred(QStringLiteral("音色下载失败"), cause);
            });

    connect(m_language, &QComboBox::currentIndexChanged, this, [this]() {
        fillVoices();
        saveSettings();
    });
    connect(m_voice, &QComboBox::currentIndexChanged, this, [this]() {
        updateVoiceState();
        saveSettings();
    });
    connect(m_speaker, &QSpinBox::valueChanged, this, [this]() { saveSettings(); });
    connect(m_speed, &QDoubleSpinBox::valueChanged, this, [this]() { saveSettings(); });
    connect(m_device, &QComboBox::activated, this, [this]() { saveSettings(); });
    connect(m_autoCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (!on) stop();
        saveSettings();
    });
    connect(m_downloadBtn, &QPushButton::clicked, this, [this]() {
        const int index = currentVoiceIndex();
        if (index < 0) return;
        m_installer->install(TtsVoices::all().at(index));
        updateVoiceState();
    });
    connect(m_speakBtn, &QPushButton::clicked, this, [this]() { speak(m_text->text()); });
    connect(m_stopBtn, &QPushButton::clicked, this, &VoiceOutputCard::stop);

    auto* devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, &VoiceOutputCard::refreshDevices);
}

void VoiceOutputCard::loadSettings()
{
    QSettings s(ConfigManager::configFilePath(), QSettings::IniFormat);
    s.beginGroup("tts");
    m_loading = true;
    const int language = m_language->findData(s.value("language", "auto"));
    m_language->setCurrentIndex(qMax(0, language));
    fillVoices();
    const int voice = m_voice->findData(s.value("voice"));
    m_voice->setCurrentIndex(qMax(0, voice));
    m_speed->setValue(s.value("speed", 1.0).toDouble());
    m_autoCheck->setChecked(s.value("speakTranslations", false).toBool());

    const QString device = s.value("outputDevice").toString();
    if (!device.isEmpty()) {
        // 保存的设备暂时不在（拔掉、驱动异常）也保留选择，不能悄悄改从扬声器出声
        if (m_device->findData(device) < 0) m_device->addItem(device, device);
        m_device->setCurrentIndex(m_device->findData(device));
    }
    updateVoiceState();
    m_speaker->setValue(s.value("speaker", 0).toInt());
    m_loading = false;
}

void VoiceOutputCard::saveSettings() const
{
    if (m_loading) return;
    QSettings s(ConfigManager::configFilePath(), QSettings::IniFormat);
    s.beginGroup("tts");
    s.setValue("language", m_language->currentData());
    s.setValue("voice", m_voice->currentData());
    s.setValue("speaker", m_speaker->value());
    s.setValue("speed", m_speed->value());
    s.setValue("outputDevice", m_device->currentData());
    s.setValue("speakTranslations", m_autoCheck->isChecked());
}

QString VoiceOutputCard::voiceLanguage() const
{
    const QString chosen = m_language->currentData().toString();
    return chosen == QStringLiteral("auto") ? m_targetLanguage : chosen;
}

void VoiceOutputCard::setTargetLanguage(const QString& code)
{
    // zh-Hans / zh-Hant 共用中文音色
    const QString language = code.section(QLatin1Char('-'), 0, 0);
    if (language == m_targetLanguage) return;
    m_targetLanguage = language;
    if (m_language->currentData().toString() != QStringLiteral("auto")) return;
    stop();
    const bool loading = m_loading;
    m_loading = true;   // 跟随目标语言换音色不算用户选择，不覆盖已保存的音色
    fillVoices();
    const QSettings s(ConfigManager::configFilePath(), QSettings::IniFormat);
    const int saved = m_voice->findData(s.value("tts/voice"));
    if (saved >= 0) m_voice->setCurrentIndex(saved);
    m_loading = loading;
}

void VoiceOutputCard::fillVoices()
{
    const QString language = voiceLanguage();
    {
        const QSignalBlocker blocker(m_voice);
        m_voice->clear();
        for (const TtsVoice& v : TtsVoices::all()) {
            if (v.language == language) m_voice->addItem(v.name, v.id);
        }
    }
    updateVoiceState();
}

int VoiceOutputCard::currentVoiceIndex() const
{
    const QString id = m_voice->currentData().toString();
    const auto& voices = TtsVoices::all();
    for (int i = 0; i < voices.size(); ++i) {
        if (voices.at(i).id == id) return i;
    }
    return -1;
}

void VoiceOutputCard::updateVoiceState()
{
    const bool installed = TtsVoiceInstaller::isInstalled(m_voice->currentData().toString());
    const bool busy = m_installer && m_installer->isBusy();
    m_downloadBtn->setVisible(!installed);
    m_downloadBtn->setEnabled(!busy);
    m_speakBtn->setEnabled(installed);
    // 说话人数要加载模型后才知道，先放开到一个够用的上限，合成后收紧
    m_speaker->setMaximum(999);
    const bool hasVoice = m_voice->count() > 0;
    if (!hasVoice) m_downloadBtn->setVisible(false);
    if (busy) return;
    if (!hasVoice) m_statusLabel->setText(tr("No voice is available for the target language"));
    else m_statusLabel->setText(installed ? QString() : tr("This voice is not downloaded yet"));
}

void VoiceOutputCard::refreshDevices()
{
    const QString current = m_device->currentData().toString();
    const QSignalBlocker blocker(m_device);
    m_device->clear();
    m_device->addItem(tr("System default"), QString());
    for (const QAudioDevice& d : QMediaDevices::audioOutputs())
        m_device->addItem(d.description(), d.description());
    if (!current.isEmpty()) {
        if (m_device->findData(current) < 0) m_device->addItem(current, current);
        m_device->setCurrentIndex(m_device->findData(current));
    }
}

void VoiceOutputCard::setCallDevice(const QString& name)
{
    if (name == m_callDevice) return;
    stop();   // 正在读的内容不能换到另一个设备上继续
    m_callDevice = name;
}

bool VoiceOutputCard::isVoiceReady() const
{
    return TtsVoiceInstaller::isInstalled(m_voice->currentData().toString());
}

void VoiceOutputCard::speakTranslation(const QString& source, const QString& translation)
{
    if (!m_autoCheck->isChecked() && m_callDevice.isEmpty()) return;
    if (translation.isEmpty() || translation == source) return;
    speak(translation);
}

void VoiceOutputCard::speak(const QString& text)
{
    if (!m_engine || text.trimmed().isEmpty()) return;
    const QString id = m_voice->currentData().toString();
    if (!TtsVoiceInstaller::isInstalled(id)) {
        fail(QStringLiteral("所选音色尚未下载，请在“AI 增强”页的“语音输出”里下载"));
        return;
    }
    m_engine->synthesize({ TtsVoiceInstaller::voiceDir(id), text.trimmed(),
                           m_speaker->value(), float(m_speed->value()) });
}

void VoiceOutputCard::stop()
{
    if (m_engine) m_engine->cancel();
    m_playQueue.clear();
    releaseSink();
}

void VoiceOutputCard::onSynthesized(const std::vector<float>& samples, int sampleRate, int speakerCount)
{
    m_speaker->setMaximum(qMax(0, speakerCount - 1));
    m_playQueue.append({ samples, sampleRate });
    if (!m_sink) playNext();
}

void VoiceOutputCard::playNext()
{
    releaseSink();
    if (m_playQueue.isEmpty()) return;

    const QString wanted = m_callDevice.isEmpty() ? m_device->currentData().toString() : m_callDevice;
    QAudioDevice device;
    if (wanted.isEmpty()) {
        device = QMediaDevices::defaultAudioOutput();
    } else {
        for (const QAudioDevice& d : QMediaDevices::audioOutputs()) {
            if (d.description() == wanted) device = d;
        }
    }
    if (device.isNull()) {
        fail(QStringLiteral("找不到输出设备：%1").arg(wanted.isEmpty() ? QStringLiteral("系统默认") : wanted));
        return;
    }

    // 按设备自身格式播放，避免虚拟声卡两端采样率不一致时无声
    const QAudioFormat format = device.preferredFormat();
    const Audio audio = m_playQueue.takeFirst();
    const QByteArray pcm = toDevicePcm(audio.samples, audio.sampleRate, format);
    if (pcm.isEmpty()) {
        fail(QStringLiteral("输出设备的音频格式不受支持"));
        return;
    }

    m_buffer = new QBuffer(this);
    m_buffer->setData(pcm);
    m_buffer->open(QIODevice::ReadOnly);
    m_sink = new QAudioSink(device, format, this);
    connect(m_sink, &QAudioSink::stateChanged, this, [this, sink = m_sink](QAudio::State state) {
        if (sink != m_sink) return;
        if (state == QAudio::IdleState) playNext();
        else if (state == QAudio::StoppedState && sink->error() != QAudio::NoError)
            fail(QStringLiteral("无法打开输出设备，请检查是否被独占"));
    }, Qt::QueuedConnection);
    m_sink->start(m_buffer);
    if (m_sink->error() != QAudio::NoError) fail(QStringLiteral("无法打开输出设备，请检查是否被独占"));
}

void VoiceOutputCard::releaseSink()
{
    if (!m_sink) return;
    m_sink->disconnect(this);
    m_sink->stop();
    m_sink->deleteLater();
    m_sink = nullptr;
    m_buffer->deleteLater();
    m_buffer = nullptr;
}

void VoiceOutputCard::fail(const QString& cause)
{
    LOG_WARN("Voice output failed, playback queue cleared");
    m_playQueue.clear();
    releaseSink();
    emit errorOccurred(QStringLiteral("语音输出失败"), cause);
}

void VoiceOutputCard::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) retranslateUi();
    QFrame::changeEvent(event);
}

void VoiceOutputCard::retranslateUi()
{
    m_titleLabel->setText(tr("Voice output"));
    m_engineLabel->setText(tr("Speech engine"));
    m_engineCombo->setItemText(0, tr("Local (offline)"));
    m_languageLabel->setText(tr("Voice language"));
    m_language->setItemText(0, tr("Follow target language"));
    m_voiceLabel->setText(tr("Voice"));
    m_speakerLabel->setText(tr("Speaker number"));
    m_speedLabel->setText(tr("Speed"));
    m_hintLabel->setText(tr("To let the other side of a call hear it, use the call scene buttons "
                            "under Output Device in basic settings."));
    m_autoCheck->setToolTip(tr("Read translated dictation aloud. Requires translation to be on. "
                               "With speakers, the microphone may pick the speech up again."));
    m_text->setPlaceholderText(tr("Type text to try the voice"));
    m_downloadBtn->setText(tr("Download"));
    m_speakBtn->setText(tr("Try"));
    m_stopBtn->setText(tr("Stop"));
    if (m_device && m_device->count() > 0) m_device->setItemText(0, tr("System default"));
}
