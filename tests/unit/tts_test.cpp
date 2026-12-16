#include <gtest/gtest.h>
#include <QSet>
#include <cstring>
#include "services/tts/PcmConvert.h"
#include "services/tts/TtsVoices.h"

namespace {
QAudioFormat deviceFormat(int rate, int channels, QAudioFormat::SampleFormat sample)
{
    QAudioFormat f;
    f.setSampleRate(rate);
    f.setChannelCount(channels);
    f.setSampleFormat(sample);
    return f;
}
}

TEST(TtsVoices, IdsAreUniqueAndLanguagesNamed)
{
    QSet<QString> ids;
    for (const TtsVoice& v : TtsVoices::all()) {
        EXPECT_FALSE(ids.contains(v.id)) << v.id.toStdString();
        ids.insert(v.id);
        EXPECT_NE(TtsVoices::languageName(v.language), v.language) << v.language.toStdString();
        EXPECT_TRUE(TtsVoices::downloadUrl(v).endsWith(v.id + ".tar.bz2"));
        if (v.language != QLatin1String("en"))
            EXPECT_NE(TtsVoices::sampleText(v.language), TtsVoices::sampleText("en")) << v.language.toStdString();
    }
    EXPECT_FALSE(ids.isEmpty());
}

TEST(PcmConvert, ResamplesAndDuplicatesChannels)
{
    const std::vector<float> mono(22050, 0.5f);
    const QByteArray pcm = toDevicePcm(mono, 22050, deviceFormat(48000, 2, QAudioFormat::Int16));
    ASSERT_EQ(pcm.size(), 48000 * 2 * 2);
    qint16 first[2];
    std::memcpy(first, pcm.constData(), sizeof(first));
    EXPECT_EQ(first[0], first[1]);
    EXPECT_NEAR(first[0], 16383, 1);
}

TEST(PcmConvert, ClipsOutOfRangeAndRejectsBadInput)
{
    const QByteArray pcm = toDevicePcm({ 2.0f }, 16000, deviceFormat(16000, 1, QAudioFormat::Int16));
    ASSERT_EQ(pcm.size(), 2);
    qint16 v;
    std::memcpy(&v, pcm.constData(), 2);
    EXPECT_EQ(v, 32767);
    EXPECT_TRUE(toDevicePcm({}, 16000, deviceFormat(16000, 1, QAudioFormat::Int16)).isEmpty());
    EXPECT_TRUE(toDevicePcm({ 0.1f }, 0, deviceFormat(16000, 1, QAudioFormat::Int16)).isEmpty());
}
