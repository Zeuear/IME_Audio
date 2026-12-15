#pragma once
#include <QString>

// @brief 读写系统默认录音设备，让通话软件不用手动选麦克风。仅 Windows 支持
namespace SystemAudioInput {

// Windows 按用途分别记默认设备：网页、录音软件多用 console / multimedia，通话软件用 communications
struct Defaults {
    QString console;
    QString multimedia;
    QString communications;
};

bool supported();
Defaults current();
// id 与 QAudioDevice::id() 一致
bool setAll(const QString& id);
// 只还原仍指向 ours 的项：用户中途自己改过的不覆盖
void restore(const Defaults& saved, const QString& ours);

}
