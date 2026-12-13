#pragma once
#include <QtGlobal>

// 测试默认跑 Qt 离屏平台（见 widget_app_environment.cpp），不弹窗、不动真鼠标/键盘。
// 依赖真实平台字体度量、焦点、全局按键注入的用例用它判断：设 IMEAUDIO_TEST_NATIVE=1 才运行。
inline bool nativeDesktopTests() { return qEnvironmentVariableIntValue("IMEAUDIO_TEST_NATIVE") != 0; }
