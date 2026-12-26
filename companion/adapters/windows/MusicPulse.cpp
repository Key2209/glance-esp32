#include "MusicPulse.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <cmath>
#include <vector>
#include <windows.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#ifndef __IAudioMeterInformation_INTERFACE_DEFINED__
struct IAudioMeterInformation : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float *peak) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT *count) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT32 count, float *peaks) = 0;
    virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD *mask) = 0;
};
__CRT_UUID_DECL(IAudioMeterInformation, 0xc02216f6, 0x8c67, 0x4b5b, 0x9d, 0x00, 0xd0, 0x08, 0xe7, 0x3e, 0x00, 0x64)
#endif

namespace glance {
namespace {

using Microsoft::WRL::ComPtr;

bool isQQMusic(DWORD pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t path[1024];
    DWORD length = 1024;
    const bool match = QueryFullProcessImageNameW(process, 0, path, &length) &&
        QFileInfo(QString::fromWCharArray(path, int(length))).fileName().compare(
            QStringLiteral("QQMusic.exe"), Qt::CaseInsensitive) == 0;
    CloseHandle(process);
    return match;
}

struct Session {
    ComPtr<IAudioMeterInformation> meter;
    ComPtr<ISimpleAudioVolume> volume;
    ComPtr<IAudioEndpointVolume> output;

    float peak() const
    {
        BOOL muted = FALSE;
        float level = 0;
        if (FAILED(output->GetMute(&muted)) || muted || FAILED(volume->GetMute(&muted)) || muted ||
            FAILED(meter->GetPeakValue(&level))) return 0;
        return level;
    }
};

std::vector<Session> qqSessions()
{
    std::vector<Session> matches;
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDeviceCollection> outputs;
    UINT count = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                IID_PPV_ARGS(devices.GetAddressOf()))) ||
        FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, outputs.GetAddressOf())) ||
        FAILED(outputs->GetCount(&count))) return matches;
    for (UINT index = 0; index < count; ++index) {
        ComPtr<IMMDevice> device;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> sessions;
        int total = 0;
        if (FAILED(outputs->Item(index, device.GetAddressOf())) ||
            FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                    reinterpret_cast<void **>(manager.GetAddressOf()))) ||
            FAILED(manager->GetSessionEnumerator(sessions.GetAddressOf())) ||
            FAILED(sessions->GetCount(&total))) continue;
        for (int number = 0; number < total; ++number) {
            ComPtr<IAudioSessionControl> control;
            ComPtr<IAudioSessionControl2> info;
            DWORD pid = 0;
            Session match;
            if (FAILED(sessions->GetSession(number, control.GetAddressOf())) || FAILED(control.As(&info)) ||
                info->GetProcessId(&pid) != S_OK || !pid || !isQQMusic(pid) ||
                FAILED(control.As(&match.meter)) || FAILED(control.As(&match.volume)) ||
                FAILED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                        reinterpret_cast<void **>(match.output.GetAddressOf())))) continue;
            matches.push_back(std::move(match));
        }
    }
    return matches;
}

}

int lyricAccent(const QVector<quint16> &offsets, int elapsedMs, int lengthMs)
{
    if (offsets.isEmpty() || elapsedMs < 0 || elapsedMs >= lengthMs) return 0;
    int previous = -450;
    int group = 0;
    for (int index = 0; index < offsets.size(); ++index) {
        const int cue = offsets.at(index);
        if (cue > elapsedMs) break;
        if (cue - previous < 450) continue;
        previous = cue;
        if (elapsedMs - cue < 85) {
            const int next = index + 1 < offsets.size() ? offsets.at(index + 1) : lengthMs;
            const int energy = qBound(0, (550 - (next - cue)) / 6, 65);
            return (group == 0 ? 116 : group % 2 ? 54 : 85) + energy;
        }
        ++group;
    }
    return 0;
}

int PeakDetector::sample(float peak, qint64 nowMs)
{
    if (!std::isfinite(peak) || peak < 0 || peak > 1) return 0;
    if (!initialized_) {
        initialized_ = true;
        fast_ = slow_ = previous_ = peak;
        return 0;
    }
    const float rise = peak - fast_;
    const float attack = peak - previous_;
    previous_ = peak;
    fast_ += 0.48f * rise;
    slow_ += 0.045f * (peak - slow_);
    if (fast_ < slow_ * 1.06f + 0.004f || attack < -0.025f) armed_ = true;
    if (!armed_ || peak < 0.018f || rise < qMax(0.008f, slow_ * 0.08f) ||
        attack < qMax(0.006f, slow_ * 0.06f) || peak < slow_ * 1.015f + 0.003f) return 0;
    armed_ = false;
    if (nowMs - lastMs_ < 201) return 0;
    lastMs_ = nowMs;
    return qBound(1, qRound(310.f * rise / (slow_ + 0.17f) + 55.f * peak), 255);
}

MusicPulse::~MusicPulse()
{
    {
        QMutexLocker lock(&mutex_);
        closing_ = true;
        changed_.wakeOne();
    }
    wait();
}

void MusicPulse::setActive(bool active)
{
    QMutexLocker lock(&mutex_);
    if (active == active_) return;
    active_ = active;
    if (active && !isRunning()) start();
    changed_.wakeOne();
}

void MusicPulse::run()
{
    const auto initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(initialized)) return;
    QElapsedTimer clock;
    clock.start();
    QMutexLocker lock(&mutex_);
    while (!closing_) {
        if (!active_) {
            changed_.wait(&mutex_);
            continue;
        }
        PeakDetector detector;
        std::vector<Session> sessions;
        qint64 refreshAt = 0;
        while (active_ && !closing_) {
            lock.unlock();
            if (clock.elapsed() >= refreshAt) {
                sessions = qqSessions();
                refreshAt = clock.elapsed() + (sessions.empty() ? 1200 : 5000);
            }
            lock.relock();
            if (!active_ || closing_) break;
            lock.unlock();
            float peak = 0;
            for (const auto &session : sessions) peak = qMax(peak, session.peak());
            const int strength = detector.sample(peak, clock.elapsed());
            lock.relock();
            if (active_ && !closing_) {
                if (strength) emit pulse(strength);
                changed_.wait(&mutex_, sessions.empty() ? 1200 : 20);
            }
        }
    }
    lock.unlock();
    CoUninitialize();
}

}
