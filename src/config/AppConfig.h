#pragma once
#include <QMap>
#include <QString>
#include <QKeySequence>
#include "utils/AppPaths.h"
#include "translation/LanguageRouting.h"

// macOS 上 Qt 把 Ctrl 映射为 ⌘，Ctrl+Alt+Y 会与应用级快捷键冲突；⌃⌥Y 不占用系统绑定
#ifdef Q_OS_MACOS
inline const QString kDefaultHotkey = QStringLiteral("Alt+Meta+Y");
#else
inline const QString kDefaultHotkey = QStringLiteral("Ctrl+Alt+Y");
#endif

enum class AsrBackendKind {
    Sherpa = 0,
    Gemini = 1,
    Groq = 2,
    Gladia = 3,
};

struct AudioConfig {
    static constexpr int kInvalidDeviceId = -1;
    inline static const QString kDefaultDeviceName = QStringLiteral("系统默认录音设备");

    int deviceId = kInvalidDeviceId;
    QString deviceName = kDefaultDeviceName;
    int sampleRate = 16000;
    int channels = 1;
    int bitsPerSample = 16;
    int voiceThreshold = 500;
    int silenceTimeoutMs = 800;
    int minRecordMs = 300;
    int maxSegmentMs = 20000;   // 自动监听时单句最长时长，超过就强制切句
};

struct SherpaConfig {
    QString vadPath = AppPaths::vadModelFile();
    bool useGpu = false;
    int threads = 4;
    QString languageModel;
    QString localModelRepoId;
    QString hotwords;
    float hotscores = 1.5;
};

enum class AiEngine {
    Gemini = 0,
    OpenAi = 1,
    Ollama = 2,
    Local = 3,
    OpenWebUi = 4,
};

struct EngineSettings {
    QString url;
    QString key;
    QString model;
    QString translateModel;
};
// 本机 Open WebUI 后端的默认地址：首次切到该引擎且没填过地址时自动带入
inline const QString kOpenWebUiDefaultUrl = QStringLiteral("https://127.0.0.1:8081");

struct PolishConfig {
    AiEngine engine = AiEngine::Gemini;
    QMap<AiEngine, EngineSettings> engines;
    bool enableAiEnhancement = false;
    QString projectId;
    QString prompt;
    QString vocab;
    QString aiStyle;
    QString targetLang;
    bool translateEnabled = false;
    QString translateSourceLang = "auto"; 
    bool allowSelfSigned = true;


    EngineSettings current() const { return engines.value(engine); }
    EngineSettings& editCurrent() { return engines[engine]; }

    QString activeTargetLang() const {
        return translateEnabled ? targetLang : QStringLiteral("不翻译");
    }
    bool usesLocalTranslation() const { return engine == AiEngine::Local; }
    bool translationOnlyEngine() const { return usesLocalTranslation() || engine == AiEngine::OpenWebUi; }
    bool sendsGlossaryToTranslator() const { return engine != AiEngine::OpenWebUi; }
    bool canChooseTranslateModel() const { return engine == AiEngine::OpenAi || engine == AiEngine::Ollama; }
    // 实际用于翻译的模型：Gemini 等没有单独的翻译模型，始终和润色同一个
    QString effectiveTranslateModel() const {
        const EngineSettings s = current();
        return canChooseTranslateModel() && !s.translateModel.trimmed().isEmpty() ? s.translateModel.trimmed() : s.model;
    }
    // 云端引擎缺必填项时请求注定失败：Gemini 要 Key，OpenAI 兼容要地址；Ollama 有默认地址
    bool cloudEngineConfigured() const {
        if (engine == AiEngine::Gemini) return !current().key.trimmed().isEmpty();
        if (engine == AiEngine::OpenAi || engine == AiEngine::OpenWebUi) return !current().url.trimmed().isEmpty();
        return true;
    }
    QString cloudTargetLang() const {
        return usesLocalTranslation() ? QStringLiteral("不翻译") : promptNameForStored(activeTargetLang());
    }
};

struct TermsConfig {
    QString path;
};

// 鼠标长按听写：按住指定键超过 holdMs 开始录音，松开停止。默认关闭
// 只提供中键与两个侧键：左右键长按会和选字、拖拽、右键菜单冲突
enum class MouseHoldButton { Middle = 0, Back = 1, Forward = 2 };
inline constexpr int kMouseHoldMinMs = 300;
inline constexpr int kMouseHoldMaxMs = 5000;
inline constexpr int kMouseHoldDefaultMs = 500;

struct MouseHoldConfig {
    bool enabled = false;
    MouseHoldButton button = MouseHoldButton::Middle;
    int holdMs = kMouseHoldDefaultMs;
};

struct AppConfig {
    AsrBackendKind backend = AsrBackendKind::Sherpa;
    AudioConfig audio;
    
    SherpaConfig sherpa;
    QString gladiaKey;
    QString groqKey;
    QString geminiKey;

    PolishConfig polish;

    TermsConfig terms;
    QString replaceRules;

    std::atomic<bool> continuousMode { false };
    std::atomic<bool> autoStopEnabled { true };
    std::atomic<bool> liveCaptionEnabled { true };
    int liveCaptionFontSize = 12;  
    // 字幕位置：屏幕可用区域里的比例坐标（含义见 CaptionPlacement.h），默认下方居中
    double liveCaptionX = 0.5;
    double liveCaptionY = 1.0;
    // 听写结果是否同时输入到前台窗口；关掉后结果只进"实时转录"稿子。默认开
    bool injectToForeground = true;
    bool barAlwaysOnTop = true;
    // 上次停留的形态：false = 设置窗口（首次安装默认），true = 横条。见 ADR 0005
    bool barMode = false;

    QString hotkey;
    MouseHoldConfig mouseHold;

    QString style;
    QString Language;
    bool skipUpdateReminder = false;  

    AppConfig() = default;
    AppConfig(const AppConfig& other) { *this = other; }

    AppConfig& operator=(const AppConfig& other) {
        if (this == &other) return *this;
        backend = other.backend;
        audio = other.audio;
        sherpa = other.sherpa;
        polish = other.polish;
        terms = other.terms;
        gladiaKey = other.gladiaKey;
        groqKey = other.groqKey;
        geminiKey = other.geminiKey;
        replaceRules = other.replaceRules;
        continuousMode.store(other.continuousMode.load());
        autoStopEnabled.store(other.autoStopEnabled.load());
        liveCaptionEnabled.store(other.liveCaptionEnabled.load());
        liveCaptionFontSize = other.liveCaptionFontSize;
        liveCaptionX = other.liveCaptionX;
        liveCaptionY = other.liveCaptionY;
        injectToForeground = other.injectToForeground;
        barAlwaysOnTop = other.barAlwaysOnTop;
        barMode = other.barMode;
        hotkey = other.hotkey;
        mouseHold = other.mouseHold;
        style = other.style;
        Language = other.Language;
        skipUpdateReminder = other.skipUpdateReminder;
        return *this;
    }

};