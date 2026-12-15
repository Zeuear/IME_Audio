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

bool isVirtualCableDevice(const QString& name)
{
    return name.startsWith(QLatin1String("CABLE "), Qt::CaseInsensitive)
        || name.startsWith(QLatin1String("Voicemeeter "), Qt::CaseInsensitive);
}
