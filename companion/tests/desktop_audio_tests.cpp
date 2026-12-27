#include "adapters/windows/DesktopAudio.h"

#include <iostream>
#include <string_view>
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int mixerTest()
{
    using Microsoft::WRL::ComPtr;
    using glance::DesktopAudio;
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> output;
    ComPtr<IAudioClient> client;
    CHECK(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                     IID_PPV_ARGS(enumerator.GetAddressOf()))));
    CHECK(SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &output)));
    CHECK(SUCCEEDED(output->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                    reinterpret_cast<void **>(client.GetAddressOf()))));
    WAVEFORMATEX *format = nullptr;
    CHECK(SUCCEEDED(client->GetMixFormat(&format)));
    GUID session{};
    CHECK(SUCCEEDED(CoCreateGuid(&session)));
    const auto initialized = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_NOPERSIST,
                                                1000000, 0, format, &session);
    CoTaskMemFree(format);
    CHECK(SUCCEEDED(initialized));
    const QStringList games{"glance_desktop_audio_tests.exe"};
    const auto before = DesktopAudio::read(games);
    CHECK(before.game <= 100);
    const int target = before.game == 37 ? 38 : 37;
    CHECK(DesktopAudio::execute("GAMEVOL", target, games, {}) == "OK");
    const auto changed = DesktopAudio::read(games);
    CHECK(DesktopAudio::execute("GAMEVOL", before.game, games, {}) == "OK");
    const auto restored = DesktopAudio::read(games);
    CHECK(changed.game == target && restored.game == before.game);
    std::cout << "Test session: " << before.game << " -> " << changed.game << " -> " << restored.game << '\n';
    return 0;
}

int main(int argc, char **argv)
{
    using glance::DesktopAudio;
    if (argc == 2 && std::string_view(argv[1]) == "--verify-session") {
        CHECK(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
        const int result = mixerTest();
        CoUninitialize();
        return result;
    }
    for (const auto *verb : {"MUSICVOL", "WEBVOL", "GAMEVOL"}) {
        CHECK(DesktopAudio::execute(verb, -1, {}, {}) == "UNSUPPORTED");
        CHECK(DesktopAudio::execute(verb, 101, {}, {}) == "UNSUPPORTED");
    }
    CHECK(DesktopAudio::execute("VOL", 20, {}, {}) == "UNSUPPORTED");
    CHECK(DesktopAudio::execute("OUTPUT", 0, {}, {}) == "UNSUPPORTED");
    CHECK(DesktopAudio::execute("OUTPUT", 1, {}, {"A"}) == "UNSUPPORTED");
    CHECK(DesktopAudio::execute("OUTPUT", 8, {}, QStringList(9, "A")) == "UNSUPPORTED");
    const auto state = DesktopAudio::read({});
    CHECK(state.outputs.size() <= 8);
    CHECK(state.output >= -1 && state.output < state.outputs.size());
    for (const auto &name : state.outputs)
        CHECK(!name.isEmpty() && state.outputs.count(name) == 1);
    for (const int value : {state.music, state.browser, state.game})
        CHECK(value >= 0 && value <= 101);
    const auto stale = DesktopAudio::execute("OUTPUT", 0, {}, {QString()});
    CHECK(stale == "UNCONFIRMED" || stale == "UNSUPPORTED");
    std::cout << "default " << state.output << " music " << state.music
              << " browser " << state.browser << " game " << state.game << '\n';
    for (const auto &name : state.outputs) std::cout << name.toStdString() << '\n';
    return 0;
}
