#include "TtsVoices.h"

namespace TtsVoices {

const QList<TtsVoice>& all()
{
    static const QList<TtsVoice> voices = {
        { "vits-piper-zh_CN-huayan-medium",    "zh", "Huayan" },
        { "vits-piper-en_US-amy-medium",       "en", "Amy (US)" },
        { "vits-piper-en_US-ryan-medium",      "en", "Ryan (US)" },
        { "vits-piper-en_GB-alba-medium",      "en", "Alba (GB)" },
        { "vits-piper-hi_IN-pratham-medium",   "hi", "Pratham" },
        { "vits-piper-hi_IN-priyamvada-medium","hi", "Priyamvada" },
        { "vits-piper-ne_NP-google-medium",    "ne", "Google" },
        { "vits-piper-ne_NP-chitwan-medium",   "ne", "Chitwan" },
        { "vits-piper-ar_JO-kareem-medium",    "ar", "Kareem" },
        { "vits-piper-de_DE-thorsten-medium",  "de", "Thorsten" },
        { "vits-piper-es_ES-davefx-medium",    "es", "Davefx" },
        { "vits-piper-fr_FR-siwis-medium",     "fr", "Siwis" },
        { "vits-piper-id_ID-news_tts-medium",  "id", "News" },
        { "vits-piper-it_IT-paola-medium",     "it", "Paola" },
        { "vits-piper-pt_BR-faber-medium",     "pt", "Faber (BR)" },
        { "vits-piper-ru_RU-irina-medium",     "ru", "Irina" },
        { "vits-mms-tha",                      "th", "MMS" },
        { "vits-piper-tr_TR-dfki-medium",      "tr", "Dfki" },
        { "vits-piper-vi_VN-vais1000-medium",  "vi", "Vais1000" },
    };
    return voices;
}

QString languageName(const QString& code)
{
    static const QList<QPair<QString, QString>> names = {
        { "zh", QStringLiteral("中文") },      { "en", QStringLiteral("English") },
        { "hi", QStringLiteral("हिन्दी") },      { "ne", QStringLiteral("नेपाली") },
        { "ar", QStringLiteral("العربية") },    { "de", QStringLiteral("Deutsch") },
        { "es", QStringLiteral("Español") },   { "fr", QStringLiteral("Français") },
        { "id", QStringLiteral("Indonesia") }, { "it", QStringLiteral("Italiano") },
        { "pt", QStringLiteral("Português") }, { "ru", QStringLiteral("Русский") },
        { "th", QStringLiteral("ไทย") },        { "tr", QStringLiteral("Türkçe") },
        { "vi", QStringLiteral("Tiếng Việt") },
    };
    for (const auto& n : names) {
        if (n.first == code) return n.second;
    }
    return code;
}

QString downloadUrl(const TtsVoice& voice)
{
    return QStringLiteral("https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/%1.tar.bz2")
        .arg(voice.id);
}

}
