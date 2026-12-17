#include "VirtualCable.h"

namespace {

QString startingWith(const QStringList& names, const char* prefix)
{
    for (const QString& name : names) {
        if (name.startsWith(QLatin1String(prefix), Qt::CaseInsensitive)) return name;
    }
    return {};
}

}

VirtualCable findVirtualCable(const QStringList& outputs, const QStringList& inputs)
{
    VirtualCable cable{ startingWith(outputs, "CABLE Input"), startingWith(inputs, "CABLE Output") };
    if (cable.isValid()) return cable;

    cable = { startingWith(outputs, "Voicemeeter Input"), startingWith(inputs, "Voicemeeter Out B1") };
    // 旧版 Voicemeeter 的录音端叫 Voicemeeter Output
    if (cable.capture.isEmpty()) cable.capture = startingWith(inputs, "Voicemeeter Output");
    if (cable.isValid()) return cable;
    return {};
}

AudioPresetDevices resolveAudioPreset(AudioPreset preset, const QStringList& outputs,
                                      const QStringList& inputs, const QString& preferredMic)
{
    if (preset == AudioPreset::Voicemeeter) {
        // B1 才是标准版唯一的输出，B2/B3 属于 Banana/Potato，枚举顺序又不固定
        QString input = startingWith(inputs, "Voicemeeter Out B1");
        if (input.isEmpty()) input = startingWith(inputs, "Voicemeeter Out B");
        if (input.isEmpty()) input = startingWith(inputs, "Voicemeeter Output");
        return { startingWith(outputs, "Voicemeeter Input"), input };
    }

    AudioPresetDevices result;
    for (const QString& name : outputs) {
        if (isVirtualCableDevice(name)) continue;
        if (result.output.isEmpty()) result.output = name;
        if (name.contains(QLatin1String("headphone"), Qt::CaseInsensitive)
            || name.contains(QLatin1String("headset"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("耳机"))) {
            result.output = name;
            break;
        }
    }
    if (preset == AudioPreset::Cable) {
        result.input = startingWith(inputs, "CABLE Output");
    } else if (inputs.contains(preferredMic) && !isVirtualCableDevice(preferredMic)) {
        result.input = preferredMic;
    } else {
        for (const QString& name : inputs) {
            if (!isVirtualCableDevice(name)) { result.input = name; break; }
        }
    }
    return result;
}

bool isVirtualCableDevice(const QString& name)
{
    return name.startsWith(QLatin1String("CABLE "), Qt::CaseInsensitive)
        || name.startsWith(QLatin1String("Voicemeeter "), Qt::CaseInsensitive);
}
