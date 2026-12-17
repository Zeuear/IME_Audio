#pragma once
#include <QString>
#include <QStringList>

// @brief 按设备名认出虚拟声卡：往 playback 放声，通话软件从 capture 收到
struct VirtualCable {
    QString playback;
    QString capture;
    bool isValid() const { return !playback.isEmpty() && !capture.isEmpty(); }
};

// 两种都装了时用 CABLE：它没有自己的混音，不会和麦克风转发重复
VirtualCable findVirtualCable(const QStringList& outputs, const QStringList& inputs);
bool isVirtualCableDevice(const QString& name);

enum class AudioPreset { Normal, Cable, Voicemeeter };

// 系统默认的播放与录音设备；找不到对应设备的一项为空
struct AudioPresetDevices {
    QString output;
    QString input;
};

AudioPresetDevices resolveAudioPreset(AudioPreset preset, const QStringList& outputs,
                                      const QStringList& inputs, const QString& preferredMic);
