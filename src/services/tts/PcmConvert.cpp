#include "PcmConvert.h"
#include <algorithm>
#include <cstring>

namespace {
template <typename T>
void put(char*& out, T value)
{
    std::memcpy(out, &value, sizeof(T));
    out += sizeof(T);
}
}

QByteArray toDevicePcm(const std::vector<float>& mono, int sourceRate, const QAudioFormat& device)
{
    const int rate = device.sampleRate();
    const int channels = device.channelCount();
    const auto format = device.sampleFormat();
    if (mono.empty() || sourceRate <= 0 || rate <= 0 || channels <= 0
        || format == QAudioFormat::Unknown) {
        return {};
    }

    const qint64 frames = qint64(mono.size()) * rate / sourceRate;
    QByteArray pcm(frames * device.bytesPerFrame(), Qt::Uninitialized);
    char* out = pcm.data();
    const double step = double(sourceRate) / rate;

    for (qint64 i = 0; i < frames; ++i) {
        const double pos = i * step;
        const size_t a = std::min(size_t(pos), mono.size() - 1);
        const size_t b = std::min(a + 1, mono.size() - 1);
        const float t = float(pos - double(a));
        const float v = std::clamp(mono[a] + (mono[b] - mono[a]) * t, -1.0f, 1.0f);

        for (int c = 0; c < channels; ++c) {
            switch (format) {
            case QAudioFormat::UInt8: put(out, quint8(128 + v * 127)); break;
            case QAudioFormat::Int16: put(out, qint16(v * 32767)); break;
            case QAudioFormat::Int32: put(out, qint32(double(v) * 2147483647.0)); break;
            default:                  put(out, v); break;
            }
        }
    }
    return pcm;
}
