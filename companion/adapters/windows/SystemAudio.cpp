#include "SystemAudio.h"

#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>

namespace glance {
namespace {

using Microsoft::WRL::ComPtr;

class Output {
public:
    Output()
    {
        if (FAILED(initialized_) && initialized_ != RPC_E_CHANGED_MODE) return;
        ComPtr<IMMDeviceEnumerator> devices;
        ComPtr<IMMDevice> device;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                    IID_PPV_ARGS(devices.GetAddressOf()))) ||
            FAILED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, device.GetAddressOf()))) return;
        device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                         reinterpret_cast<void **>(endpoint.GetAddressOf()));
    }

    ~Output()
    {
        endpoint.Reset();
        if (SUCCEEDED(initialized_)) CoUninitialize();
    }

    AudioState state() const
    {
        float scalar = 0;
        BOOL muted = FALSE;
        if (!endpoint || FAILED(endpoint->GetMasterVolumeLevelScalar(&scalar)) ||
            FAILED(endpoint->GetMute(&muted))) return {};
        return {qBound(0, qRound(scalar * 100), 100), muted != FALSE};
    }

    ComPtr<IAudioEndpointVolume> endpoint;

private:
    const HRESULT initialized_ = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
};

}

AudioState SystemAudio::read()
{
    return Output{}.state();
}

QString SystemAudio::execute(const QString &verb, int value)
{
    const bool volume = verb == "VOL";
    if ((!volume && verb != "MUTE") || value < 0 || value > (volume ? 100 : 1))
        return QStringLiteral("UNSUPPORTED");
    Output output;
    if (!output.endpoint) return QStringLiteral("UNSUPPORTED");
    const HRESULT result = volume ? output.endpoint->SetMasterVolumeLevelScalar(float(value) / 100, nullptr)
                                  : output.endpoint->SetMute(value != 0, nullptr);
    if (FAILED(result)) return QStringLiteral("FAILED");
    const auto actual = output.state();
    const bool matched = actual.volume <= 100 &&
                         (volume ? actual.volume == value : actual.muted == bool(value));
    return matched ? QStringLiteral("OK") : QStringLiteral("UNCONFIRMED");
}

}
