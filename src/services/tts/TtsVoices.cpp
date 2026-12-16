#include "TtsVoices.h"

namespace TtsVoices {

const QList<TtsVoice>& all()
{
    static const QList<TtsVoice> voices = {
        { "vits-piper-zh_CN-huayan-medium",                "zh", "Huayan" },
        { "vits-piper-zh_CN-chaowen-medium",               "zh", "Chaowen" },
        { "vits-piper-zh_CN-xiao_ya-medium",               "zh", "Xiao Ya" },
        { "vits-piper-en_US-amy-medium",                   "en", "Amy (US)" },
        { "vits-piper-en_US-ryan-medium",                  "en", "Ryan (US)" },
        { "vits-piper-en_US-lessac-medium",                "en", "Lessac (US)" },
        { "vits-piper-en_US-ljspeech-medium",              "en", "LJSpeech (US)" },
        { "vits-piper-en_US-kristin-medium",               "en", "Kristin (US)" },
        { "vits-piper-en_US-hfc_female-medium",            "en", "HFC Female (US)" },
        { "vits-piper-en_US-hfc_male-medium",              "en", "HFC Male (US)" },
        { "vits-piper-en_US-joe-medium",                   "en", "Joe (US)" },
        { "vits-piper-en_US-john-medium",                  "en", "John (US)" },
        { "vits-piper-en_US-bryce-medium",                 "en", "Bryce (US)" },
        { "vits-piper-en_US-norman-medium",                "en", "Norman (US)" },
        { "vits-piper-en_US-sam-medium",                   "en", "Sam (US)" },
        { "vits-piper-en_GB-alba-medium",                  "en", "Alba (GB)" },
        { "vits-piper-en_GB-alan-medium",                  "en", "Alan (GB)" },
        { "vits-piper-en_GB-cori-medium",                  "en", "Cori (GB)" },
        { "vits-piper-en_GB-jenny_dioco-medium",           "en", "Jenny (GB)" },
        { "vits-piper-en_GB-northern_english_male-medium", "en", "Northern Male (GB)" },
        { "vits-piper-hi_IN-pratham-medium",               "hi", "Pratham" },
        { "vits-piper-hi_IN-priyamvada-medium",            "hi", "Priyamvada" },
        { "vits-piper-hi_IN-rohan-medium",                 "hi", "Rohan" },
        { "vits-piper-ne_NP-google-medium",                "ne", "Google" },
        { "vits-piper-ne_NP-chitwan-medium",               "ne", "Chitwan" },
        { "vits-piper-ar_JO-kareem-medium",                "ar", "Kareem" },
        { "vits-piper-ar_JO-SA_dii-high",                  "ar", "Dii" },
        { "vits-piper-ar_JO-SA_miro_V2-high",              "ar", "Miro" },
        { "vits-piper-de_DE-thorsten-medium",              "de", "Thorsten" },
        { "vits-piper-de_DE-dii-high",                     "de", "Dii" },
        { "vits-piper-de_DE-miro-high",                    "de", "Miro" },
        { "vits-piper-es_ES-davefx-medium",                "es", "Davefx (ES)" },
        { "vits-piper-es_ES-miro-high",                    "es", "Miro (ES)" },
        { "vits-piper-es_MX-ald-medium",                   "es", "Ald (MX)" },
        { "vits-piper-es_MX-claude-high",                  "es", "Claude (MX)" },
        { "vits-piper-fr_FR-siwis-medium",                 "fr", "Siwis" },
        { "vits-piper-fr_FR-tom-medium",                   "fr", "Tom" },
        { "vits-piper-fr_FR-miro-high",                    "fr", "Miro" },
        { "vits-piper-id_ID-news_tts-medium",              "id", "News" },
        { "vits-piper-it_IT-paola-medium",                 "it", "Paola" },
        { "vits-piper-it_IT-dii-high",                     "it", "Dii" },
        { "vits-piper-it_IT-miro-high",                    "it", "Miro" },
        { "vits-piper-pt_BR-faber-medium",                 "pt", "Faber (BR)" },
        { "vits-piper-pt_BR-cadu-medium",                  "pt", "Cadu (BR)" },
        { "vits-piper-pt_BR-jeff-medium",                  "pt", "Jeff (BR)" },
        { "vits-piper-pt_PT-tugao-medium",                 "pt", QStringLiteral("Tugão (PT)") },
        { "vits-piper-ru_RU-irina-medium",                 "ru", "Irina" },
        { "vits-piper-ru_RU-denis-medium",                 "ru", "Denis" },
        { "vits-piper-ru_RU-dmitri-medium",                "ru", "Dmitri" },
        { "vits-piper-ru_RU-ruslan-medium",                "ru", "Ruslan" },
        { "vits-mms-tha",                                  "th", "MMS" },
        { "vits-piper-tr_TR-dfki-medium",                  "tr", "Dfki" },
        { "vits-piper-tr_TR-fahrettin-medium",             "tr", "Fahrettin" },
        { "vits-piper-tr_TR-fettah-medium",                "tr", "Fettah" },
        { "vits-piper-vi_VN-vais1000-medium",              "vi", "Vais1000" },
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

QString sampleText(const QString& code)
{
    static const QList<QPair<QString, QString>> texts = {
        { "zh", QStringLiteral("你好，这是语音输出的试听。") },
        { "en", QStringLiteral("Hello, this is a preview of the voice output.") },
        { "hi", QStringLiteral("नमस्ते, यह आवाज़ का नमूना है।") },
        { "ne", QStringLiteral("नमस्ते, यो आवाजको नमुना हो।") },
        { "ar", QStringLiteral("مرحبا، هذه معاينة للصوت.") },
        { "de", QStringLiteral("Hallo, das ist eine Hörprobe der Sprachausgabe.") },
        { "es", QStringLiteral("Hola, esta es una muestra de la voz.") },
        { "fr", QStringLiteral("Bonjour, ceci est un aperçu de la voix.") },
        { "id", QStringLiteral("Halo, ini adalah contoh suara.") },
        { "it", QStringLiteral("Ciao, questa è un'anteprima della voce.") },
        { "pt", QStringLiteral("Olá, esta é uma amostra da voz.") },
        { "ru", QStringLiteral("Здравствуйте, это пример голоса.") },
        { "th", QStringLiteral("สวัสดี นี่คือตัวอย่างเสียง") },
        { "tr", QStringLiteral("Merhaba, bu sesin bir örneğidir.") },
        { "vi", QStringLiteral("Xin chào, đây là bản nghe thử giọng nói.") },
    };
    for (const auto& t : texts) {
        if (t.first == code) return t.second;
    }
    return texts.at(1).second;
}

QString downloadUrl(const TtsVoice& voice)
{
    return QStringLiteral("https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/%1.tar.bz2")
        .arg(voice.id);
}

}
