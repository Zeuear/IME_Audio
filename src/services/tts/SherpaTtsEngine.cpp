#include "SherpaTtsEngine.h"
#include "c-api.h"
#include "utils/Logger.h"

#include <QDir>
#include <QElapsedTimer>
#include <QThread>

#include <functional>

namespace {
using ChunkHandler = std::function<bool(const float*, int32_t)>;

int32_t onChunk(const float* samples, int32_t n, float, void* arg)
{
    return (*static_cast<ChunkHandler*>(arg))(samples, n) ? 1 : 0;
}
}

SherpaTtsEngine::SherpaTtsEngine(QObject* parent) : QObject(parent)
{
    m_pool.setMaxThreadCount(1);
}

SherpaTtsEngine::~SherpaTtsEngine()
{
    cancel();
    m_pool.waitForDone();
    unload();
}

void SherpaTtsEngine::synthesize(const Request& request)
{
    const quint64 generation = m_generation.load();
    m_pool.start([this, request, generation]() { run(request, generation); });
}

void SherpaTtsEngine::cancel()
{
    ++m_generation;
}

void SherpaTtsEngine::releaseModel()
{
    m_pool.start([this]() { unload(); });
}

void SherpaTtsEngine::unload()
{
    if (m_tts) SherpaOnnxDestroyOfflineTts(m_tts);
    m_tts = nullptr;
    m_loadedDir.clear();
}

bool SherpaTtsEngine::load(const QString& modelDir)
{
    if (m_tts && m_loadedDir == modelDir) return true;
    unload();

    const QDir dir(modelDir);
    const QStringList models = dir.entryList({ "*.onnx" }, QDir::Files);
    // 缺文件时 sherpa 会直接结束进程，必须自己先查
    if (models.isEmpty() || !dir.exists("tokens.txt")) return false;

    // 有 fp32 就不用 int8：部分包里的 model.int8.onnx 只是占位文件，加载它会让进程崩溃
    QString modelFile = models.first();
    for (const QString& f : models) {
        if (!f.contains(QLatin1String("int8"))) { modelFile = f; break; }
    }
    const QByteArray model = dir.filePath(modelFile).toUtf8();
    const QByteArray tokens = dir.filePath("tokens.txt").toUtf8();
    const QByteArray dataDir = dir.exists("espeak-ng-data") ? dir.filePath("espeak-ng-data").toUtf8() : QByteArray();
    const QByteArray lexicon = dir.exists("lexicon.txt") ? dir.filePath("lexicon.txt").toUtf8() : QByteArray();
    // 中文音色带数字、日期等读法规则，不传会把数字跳过
    QStringList fsts;
    for (const QString& f : dir.entryList({ "*.fst" }, QDir::Files)) fsts << dir.filePath(f);
    const QByteArray ruleFsts = fsts.join(QLatin1Char(',')).toUtf8();

    SherpaOnnxOfflineTtsConfig config{};
    config.model.vits.model = model.constData();
    config.model.vits.tokens = tokens.constData();
    config.model.vits.data_dir = dataDir.constData();
    config.model.vits.lexicon = lexicon.constData();
    config.model.vits.noise_scale = 0.667f;
    config.model.vits.noise_scale_w = 0.8f;
    config.model.vits.length_scale = 1.0f;
    config.model.num_threads = qBound(2, QThread::idealThreadCount() / 2, 4);
    config.model.provider = "cpu";
    config.max_num_sentences = 1;
    config.rule_fsts = ruleFsts.constData();

    m_tts = SherpaOnnxCreateOfflineTts(&config);
    if (!m_tts) return false;
    m_loadedDir = modelDir;
    return true;
}

void SherpaTtsEngine::run(const Request& request, quint64 generation)
{
    if (generation != m_generation.load()) return;

    if (!load(request.modelDir)) {
        LOG_ERROR(QString("TTS model load failed: %1").arg(request.modelDir));
        emit failed(request.tag, QStringLiteral("语音模型加载失败，请删除后重新下载（部分平台的运行库不含语音合成）"));
        return;
    }

    const int speakers = SherpaOnnxOfflineTtsNumSpeakers(m_tts);
    const int speaker = request.speaker < speakers ? request.speaker : 0;

    QElapsedTimer timer;
    timer.start();
    SherpaOnnxGenerationConfig generation_config{};
    generation_config.sid = speaker;
    generation_config.speed = request.speed;
    generation_config.silence_scale = 0.2f;
    const int sampleRate = SherpaOnnxOfflineTtsSampleRate(m_tts);
    int chunks = 0;
    qint64 firstChunkMs = 0;
    // 按句交出去播放，不等整段合成完；返回 false 让 sherpa 提前停下
    ChunkHandler handler = [&](const float* samples, int32_t n) {
        if (generation != m_generation.load()) return false;
        if (samples && n > 0) {
            if (chunks++ == 0) firstChunkMs = timer.elapsed();
            emit synthesized(request.tag, std::vector<float>(samples, samples + n), sampleRate, speakers);
        }
        return true;
    };
    const SherpaOnnxGeneratedAudio* audio = SherpaOnnxOfflineTtsGenerateWithConfig(
        m_tts, request.text.toUtf8().constData(), &generation_config, onChunk, &handler);

    // 有的模型不回调，只在最后给整段
    if (chunks == 0 && audio && audio->samples && audio->n > 0) handler(audio->samples, audio->n);
    if (audio) SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);

    if (generation != m_generation.load()) return;
    if (chunks == 0) {
        LOG_WARN("TTS produced no audio");
        emit failed(request.tag, QStringLiteral("合成结果为空，请检查文字语言与音色是否一致"));
        return;
    }
    LOG_INFO(QString("TTS synthesized %1 chars in %2 ms, first audio after %3 ms")
                 .arg(request.text.size()).arg(timer.elapsed()).arg(firstChunkMs));
    emit synthesized(request.tag, {}, sampleRate, speakers);
}
