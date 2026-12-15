#include "utils/SystemAudioInput.h"

// 暂不切换系统默认录音设备，通话场景按钮在本平台不可用
namespace SystemAudioInput {

bool supported() { return false; }
Defaults current() { return {}; }
bool setAll(const QString&) { return false; }
void restore(const Defaults&, const QString&) {}

}
