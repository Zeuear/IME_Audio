#include "TextPolishProvider.h"
#include "GeminiProvider.h"
#include "OpenAiProvider.h"
#include "OpenWebUiProvider.h"

#include <memory>

std::unique_ptr<TextPolishProvider> createTextPolishProvider(const TextPolishService::RequestParams& params) {
    if (params.aiEngine == AiEngine::OpenAi || params.aiEngine == AiEngine::Ollama) {
        return std::make_unique<OpenAiProvider>(params.aiEngine, params.apiKey);
    }
    if (params.aiEngine == AiEngine::OpenWebUi) {
        return std::make_unique<OpenWebUiProvider>(params.apiKey, params.allowSelfSigned);
    }
    return std::make_unique<GeminiProvider>();
}
