#include "MediaControl.h"
#include "QqMusic.h"

#include <QElapsedTimer>
#include <QThread>
#include <windows.h>
#include <uiautomation.h>
#include <wrl/client.h>

namespace glance {
namespace {

using Microsoft::WRL::ComPtr;

class PlayerCoordinates {
public:
    PlayerCoordinates() : previous_(SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE)) {}
    ~PlayerCoordinates() { if (previous_) SetThreadDpiAwarenessContext(previous_); }
private:
    DPI_AWARENESS_CONTEXT previous_;
};

bool playerBounds(HWND window, RECT &client)
{
    if (!GetClientRect(window, &client)) return false;
    if (IsIconic(window)) {
        WINDOWPLACEMENT placement{};
        placement.length = sizeof placement;
        if (!GetWindowPlacement(window, &placement)) return false;
        const auto &normal = placement.rcNormalPosition;
        client.right = normal.right - normal.left;
        client.bottom = normal.bottom - normal.top;
    }
    return client.right > 0 && client.bottom > 0;
}

QString click(HWND window, POINT center)
{
    RECT client{};
    if (!playerBounds(window, client) || !ScreenToClient(window, &center) || !PtInRect(&client, center))
        return QStringLiteral("UNSUPPORTED");
    const LPARAM position = MAKELPARAM(center.x, center.y);
    const auto down = SendMessageTimeoutW(window, WM_LBUTTONDOWN, MK_LBUTTON, position,
                                         SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 250, nullptr);
    const auto up = SendMessageTimeoutW(window, WM_LBUTTONUP, 0, position,
                                       SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 250, nullptr);
    return down && up ? QString{} : QStringLiteral("FAILED");
}

QString invokeButton(HWND window, const QString &caption)
{
    ComPtr<IUIAutomation> automation;
    ComPtr<IUIAutomationElement> root;
    ComPtr<IUIAutomationCondition> condition;
    ComPtr<IUIAutomationElementArray> items;
    VARIANT property{};
    property.vt = VT_I4;
    property.lVal = UIA_ButtonControlTypeId;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IUIAutomation, reinterpret_cast<void **>(automation.GetAddressOf()))) ||
        FAILED(automation->ElementFromHandle(window, root.GetAddressOf())) || !root ||
        FAILED(automation->CreatePropertyCondition(UIA_ControlTypePropertyId, property,
                                                   condition.GetAddressOf())) ||
        FAILED(root->FindAll(TreeScope_Descendants, condition.Get(), items.GetAddressOf())) || !items)
        return QStringLiteral("FAILED");

    int count = 0;
    if (FAILED(items->get_Length(&count))) return QStringLiteral("FAILED");
    for (int index = count - 1; index >= 0; --index) {
        ComPtr<IUIAutomationElement> button;
        if (FAILED(items->GetElement(index, button.GetAddressOf())) || !button) continue;
        BSTR name = nullptr;
        if (FAILED(button->get_CurrentName(&name)) || !name) continue;
        const auto text = QString::fromWCharArray(name).trimmed();
        SysFreeString(name);
        if (text != caption) continue;
        BOOL enabled = FALSE;
        if (FAILED(button->get_CurrentIsEnabled(&enabled)) || !enabled)
            return QStringLiteral("UNSUPPORTED");
        RECT bounds{};
        if (FAILED(button->get_CurrentBoundingRectangle(&bounds)) || IsRectEmpty(&bounds))
            return QStringLiteral("UNSUPPORTED");
        return click(window, {(bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2});
    }
    return QStringLiteral("UNSUPPORTED");
}

}

QString MediaControl::execute(const QString &verb, int value, const QString &title, const QString &artist,
                              bool wasPlaying, int duration)
{
    const bool toggle = verb == QStringLiteral("TOGGLE");
    const bool seek = verb == QStringLiteral("SEEK");
    if (!seek && !toggle && verb != QStringLiteral("PREV") && verb != QStringLiteral("NEXT"))
        return QStringLiteral("UNSUPPORTED");
    PlayerCoordinates coordinates;
    auto before = QqMusic::current();
    if (!before.playerWindow || before.title != title || before.artist != artist)
        return QStringLiteral("NO_PLAYER");
    if (toggle && !before.playbackKnown) return QStringLiteral("UNSUPPORTED");
    if (toggle && before.playing != wasPlaying) return QStringLiteral("OK");
    const auto window = reinterpret_cast<HWND>(before.playerWindow);
    QString error;
    if (seek) {
        RECT bounds{};
        POINT center{before.seekBounds.center().x(), before.seekBounds.center().y()};
        if (!before.seekBounds.isEmpty() && playerBounds(window, bounds) && ScreenToClient(window, &center) &&
            center.y >= bounds.bottom && center.x >= 0 && center.x < bounds.right && bounds.bottom > 20) {
            SendMessageTimeoutW(window, WM_MOUSEMOVE, 0, MAKELPARAM(center.x, bounds.bottom - 14),
                                SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 200, nullptr);
            QThread::msleep(290);
            before = QqMusic::current();
            if (before.playerWindow != reinterpret_cast<quintptr>(window) ||
                before.title != title || before.artist != artist) return QStringLiteral("NO_PLAYER");
        }
        const auto &track = before.seekBounds;
        if (track.isEmpty() || before.duration <= 0 || qAbs(before.duration - duration) > 1 ||
            value < 0 || value > duration)
            return QStringLiteral("UNSUPPORTED");
        value = qMin(value, before.duration - 1);
        if (value == before.position) return QStringLiteral("OK");
        const int inset = qBound(0, track.height() / (wasPlaying ? 3 : 9), track.width() / 12);
        const auto offset = inset + qRound(double(track.width() - 1 - 2 * inset) * value / before.duration);
        error = click(window, {track.left() + offset, track.center().y()});
    } else {
        const QString caption = toggle ? (before.playing ? QStringLiteral("暂停") : QStringLiteral("播放"))
                                      : (verb == QStringLiteral("PREV") ? QStringLiteral("上一曲")
                                                                        : QStringLiteral("下一曲"));
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return QStringLiteral("FAILED");
        error = invokeButton(window, caption);
        if (SUCCEEDED(initialized)) CoUninitialize();
    }
    if (!error.isEmpty()) return error;

    QElapsedTimer elapsed;
    elapsed.start();
    do {
        QThread::msleep(elapsed.elapsed() < 250 ? 40 : 100);
        const auto after = QqMusic::current();
        if (after.playerWindow != before.playerWindow) continue;
        if (seek) {
            if (after.title != before.title || after.artist != before.artist) break;
            if (after.duration == before.duration && after.position != before.position &&
                qAbs(after.position - value) <= qMax(2, before.duration / before.seekBounds.width()))
                return QStringLiteral("OK");
            continue;
        }
        const bool changed = toggle ? (after.title == before.title && after.artist == before.artist &&
                                       after.playbackKnown && after.playing != before.playing)
                                    : (after.title != before.title || after.artist != before.artist);
        if (changed) return QStringLiteral("OK");
    } while (elapsed.elapsed() < 1500);
    return QStringLiteral("UNCONFIRMED");
}

}
