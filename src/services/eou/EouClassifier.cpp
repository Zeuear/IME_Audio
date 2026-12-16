#include "EouClassifier.h"

#include <QDir>
#include <QFile>
#include <cmath>
#include <string>

#include "audio/separation/OrtRuntime.h"
#include "onnxruntime_c_api.h"
#include "utils/Logger.h"

namespace {
bool check(const OrtApi* api, OrtStatus* status)
{
    if (!status) return true;
    LOG_WARN(QString("EouClassifier: ONNX Runtime error: %1").arg(QString::fromUtf8(api->GetErrorMessage(status))));
    api->ReleaseStatus(status);
    return false;
}
}

struct EouClassifier::Session {
    const OrtApi* api = nullptr;
    OrtEnv* env = nullptr;
    OrtSessionOptions* options = nullptr;
    OrtSession* session = nullptr;
    OrtMemoryInfo* memory = nullptr;

    ~Session()
    {
        if (!api) return;
        if (memory) api->ReleaseMemoryInfo(memory);
        if (session) api->ReleaseSession(session);
        if (options) api->ReleaseSessionOptions(options);
        if (env) api->ReleaseEnv(env);
    }
};

EouClassifier::EouClassifier() = default;
EouClassifier::~EouClassifier() = default;

bool EouClassifier::isLoaded() const
{
    return m_session && m_tokenizer.isLoaded();
}

bool EouClassifier::load(const QString& modelDir)
{
    m_session.reset();
    const QString modelPath = QDir(modelDir).absoluteFilePath("model.onnx");
    if (!QFile::exists(modelPath) || !m_tokenizer.load(QDir(modelDir).absoluteFilePath("vocab.tsv"))) {
        LOG_WARN(QString("EouClassifier: model not found in %1").arg(modelDir));
        return false;
    }
    auto s = std::make_unique<Session>();
    s->api = OrtRuntime::api();
    if (!s->api) return false;
    const OrtApi* api = s->api;
    if (!check(api, api->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "eou", &s->env))) return false;
    if (!check(api, api->CreateSessionOptions(&s->options))) return false;
    // 每段只算一次、单句几毫秒，单线程即可，不和识别抢核
    api->SetIntraOpNumThreads(s->options, 1);
    api->SetInterOpNumThreads(s->options, 1);
    api->SetSessionGraphOptimizationLevel(s->options, ORT_ENABLE_ALL);
#ifdef Q_OS_WIN
    const std::wstring path = modelPath.toStdWString();
#else
    const std::string path = modelPath.toUtf8().toStdString();
#endif
    if (!check(api, api->CreateSession(s->env, path.c_str(), s->options, &s->session))) return false;
    if (!check(api, api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &s->memory))) return false;
    m_session = std::move(s);
    LOG_INFO(QString("EouClassifier: loaded %1").arg(modelPath));
    return true;
}

float EouClassifier::completeProbability(const QString& text) const
{
    if (!isLoaded()) return -1.f;
    const QString norm = EouTokenizer::normalize(text);
    if (norm.isEmpty()) return 1.f;
    std::vector<int64_t> ids = m_tokenizer.encode(norm);
    std::vector<int64_t> mask(ids.size(), 1);
    const int64_t shape[2] = { 1, int64_t(ids.size()) };

    const OrtApi* api = m_session->api;
    OrtValue* inputs[2] = { nullptr, nullptr };
    OrtValue* output = nullptr;
    const char* inNames[2] = { "input_ids", "attention_mask" };
    const char* outNames[1] = { "logits" };
    float prob = -1.f;
    if (check(api, api->CreateTensorWithDataAsOrtValue(m_session->memory, ids.data(), ids.size() * sizeof(int64_t),
                                                      shape, 2, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &inputs[0]))
        && check(api, api->CreateTensorWithDataAsOrtValue(m_session->memory, mask.data(), mask.size() * sizeof(int64_t),
                                                         shape, 2, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &inputs[1]))
        && check(api, api->Run(m_session->session, nullptr, inNames, inputs, 2, outNames, 1, &output))) {
        float* logits = nullptr;
        if (check(api, api->GetTensorMutableData(output, reinterpret_cast<void**>(&logits)))) {
            // softmax 取"说完"一类
            prob = 1.f / (1.f + std::exp(logits[0] - logits[1]));
        }
    }
    for (OrtValue* v : inputs)
        if (v) api->ReleaseValue(v);
    if (output) api->ReleaseValue(output);
    return prob;
}
