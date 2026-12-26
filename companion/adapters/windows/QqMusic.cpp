#include "QqMusic.h"
#include <windows.h>
#include <QFileInfo>
#include <QList>
#include <initguid.h>
#include <uiautomation.h>

namespace glance {
namespace {

void timelineFor(HWND window, QqMusic &media)
{
    IUIAutomation *automation = nullptr;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IUIAutomation, reinterpret_cast<void **>(&automation)))) return;
    IUIAutomationElement *root = nullptr;
    IUIAutomationCondition *condition = nullptr;
    IUIAutomationElementArray *items = nullptr;
    IUIAutomationCacheRequest *cache = nullptr;
    if (SUCCEEDED(automation->ElementFromHandle(window, &root)) && root &&
        SUCCEEDED(automation->CreateCacheRequest(&cache)) && cache &&
        SUCCEEDED(cache->AddProperty(UIA_NamePropertyId)) &&
        SUCCEEDED(cache->AddProperty(UIA_ControlTypePropertyId)) &&
        SUCCEEDED(cache->AddProperty(UIA_BoundingRectanglePropertyId)) &&
        SUCCEEDED(automation->CreateTrueCondition(&condition)) &&
        SUCCEEDED(root->FindAllBuildCache(TreeScope_Descendants, condition, cache, &items)) && items) {
        int count = 0;
        items->get_Length(&count);
        QList<int> times;
        QList<QRect> timeLabels;
        QList<QRect> tracks;
        for (int index = count - 1; index >= 0 && index >= count - 90; --index) {
            IUIAutomationElement *child = nullptr;
            if (FAILED(items->GetElement(index, &child)) || !child) continue;
            RECT box{};
            if (times.size() == 1 && SUCCEEDED(child->get_CachedBoundingRectangle(&box)) &&
                box.right - box.left >= 80 && box.bottom > box.top)
                tracks.append(QRect(box.left, box.top, box.right - box.left, box.bottom - box.top));
            BSTR name = nullptr;
            if (SUCCEEDED(child->get_CachedName(&name)) && name) {
                const auto caption = QString::fromWCharArray(name).trimmed();
                SysFreeString(name);
                if (!media.playbackKnown &&
                    (caption == QStringLiteral("暂停") || caption == QStringLiteral("播放"))) {
                    CONTROLTYPEID type = 0;
                    if (SUCCEEDED(child->get_CachedControlType(&type)) && type == UIA_ButtonControlTypeId) {
                        media.playbackKnown = true;
                        media.playing = caption == QStringLiteral("暂停");
                    }
                }
                if (times.size() < 2 && caption.size() == 5 && caption.at(2) == ':' && caption.at(0).isDigit() &&
                    caption.at(1).isDigit() && caption.at(3).isDigit() && caption.at(4).isDigit() &&
                    caption.right(2).toInt() < 60) {
                    times.append(caption.left(2).toInt() * 60 + caption.right(2).toInt());
                    if (SUCCEEDED(child->get_CachedBoundingRectangle(&box)))
                        timeLabels.append(QRect(box.left, box.top, box.right - box.left, box.bottom - box.top));
                }
            }
            child->Release();
            if (times.size() == 2 && media.playbackKnown) break;
        }
        if (times.size() == 2 && times.first() && times.last() <= times.first()) {
            media.duration = times.first();
            media.position = times.last();
            if (timeLabels.size() == 2) {
                const QRect elapsed = timeLabels.last(), duration = timeLabels.first();
                for (const QRect &track : tracks) {
                    if (track.left() > elapsed.right() && track.right() < duration.left() &&
                        track.width() * 2 > duration.left() - elapsed.right() &&
                        track.center().y() >= qMax(elapsed.top(), duration.top()) &&
                        track.center().y() <= qMin(elapsed.bottom(), duration.bottom())) {
                        media.seekBounds = track;
                        break;
                    }
                }
            }
        }
    }
    if (items) items->Release();
    if (cache) cache->Release();
    if (condition) condition->Release();
    if (root) root->Release();
    automation->Release();
}

struct Windows {
    HWND player = nullptr;
    QString caption;
};

bool isPlayer(HWND window)
{
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return false;
    wchar_t path[1024];
    DWORD size = 1024;
    const bool matched = QueryFullProcessImageNameW(process, 0, path, &size) &&
        QFileInfo(QString::fromWCharArray(path, int(size))).fileName().compare("QQMusic.exe", Qt::CaseInsensitive) == 0;
    CloseHandle(process);
    return matched;
}

BOOL CALLBACK findPlayer(HWND window, LPARAM context)
{
    wchar_t text[512];
    if (!GetWindowTextW(window, text, 512)) return TRUE;
    const auto caption = QString::fromWCharArray(text).trimmed();
    auto &windows = *reinterpret_cast<Windows *>(context);
    if (caption.contains(" - ") && isPlayer(window)) {
        if (windows.player && !IsWindowVisible(window)) return TRUE;
        windows.player = window;
        windows.caption = caption;
    }
    return TRUE;
}

}

QqMusic QqMusic::current()
{
    Windows windows;
    EnumWindows(findPlayer, reinterpret_cast<LPARAM>(&windows));
    if (!windows.player) return {};
    const int split = windows.caption.lastIndexOf(" - ");
    QqMusic media;
    media.title = windows.caption.left(split);
    media.artist = windows.caption.mid(split + 3);
    media.playerWindow = reinterpret_cast<quintptr>(windows.player);
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(initialized) || initialized == RPC_E_CHANGED_MODE) timelineFor(windows.player, media);
    if (SUCCEEDED(initialized)) CoUninitialize();
    return media;
}

}
