#pragma once
#include <QAudioFormat>
#include <QByteArray>
#include <vector>

// 合成结果是单声道 float（多为 22.05kHz），转成播放设备的采样率、声道数和样本格式。
// 参数无效或格式不支持时返回空
QByteArray toDevicePcm(const std::vector<float>& mono, int sourceRate, const QAudioFormat& device);
