#include "utils/SystemAudioInput.h"
#include "utils/Logger.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include "PolicyConfig.h"

namespace {

struct ComScope {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComScope() { if (SUCCEEDED(hr)) CoUninitialize(); }
};

QString defaultId(IMMDeviceEnumerator* enumerator, ERole role)
{
    QString result;
    IMMDevice* device = nullptr;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eCapture, role, &device))) return result;
    LPWSTR id = nullptr;
    if (SUCCEEDED(device->GetId(&id))) {
        result = QString::fromWCharArray(id);
        CoTaskMemFree(id);
    }
    device->Release();
    return result;
}

bool setRole(const QString& id, ERole role)
{
    if (id.isEmpty()) return false;
    // 未公开接口，系统更新后可能失效，失败要如实返回
    IPolicyConfig* policy = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_ALL,
                                  __uuidof(IPolicyConfig), reinterpret_cast<void**>(&policy));
    if (SUCCEEDED(hr)) {
        hr = policy->SetDefaultEndpoint(reinterpret_cast<PCWSTR>(id.utf16()), role);
        policy->Release();
    }
    if (FAILED(hr)) LOG_WARN(QString("Audio input | set default failed, role=%1 hr=0x%2")
                                 .arg(int(role)).arg(unsigned(hr), 8, 16, QChar('0')));
    return SUCCEEDED(hr);
}

}

namespace SystemAudioInput {

bool supported() { return true; }

Defaults current()
{
    ComScope com;
    Defaults d;
    IMMDeviceEnumerator* enumerator = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator))))
        return d;
    d.console = defaultId(enumerator, eConsole);
    d.multimedia = defaultId(enumerator, eMultimedia);
    d.communications = defaultId(enumerator, eCommunications);
    enumerator->Release();
    return d;
}

bool setAll(const QString& id)
{
    ComScope com;
    const bool console = setRole(id, eConsole);
    const bool multimedia = setRole(id, eMultimedia);
    const bool communications = setRole(id, eCommunications);
    return console && multimedia && communications;
}

void restore(const Defaults& saved, const QString& ours)
{
    ComScope com;
    const Defaults now = current();
    if (now.console == ours) setRole(saved.console, eConsole);
    if (now.multimedia == ours) setRole(saved.multimedia, eMultimedia);
    if (now.communications == ours) setRole(saved.communications, eCommunications);
}

}
