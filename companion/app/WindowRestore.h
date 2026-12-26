#pragma once

#include <QApplication>
#include <QScreen>
#include <QTimer>
#include <QWindow>
#include <qt_windows.h>

namespace glance {

inline void restoreWindow(QWindow *window)
{
    QTimer::singleShot(0, window, [window] {
        QApplication::setQuitOnLastWindowClosed(true);
        if (window->windowStates().testFlag(Qt::WindowMinimized))
            window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
        if (!window->isVisible()) window->show();

        const HWND handle = reinterpret_cast<HWND>(window->winId());
        if (IsIconic(handle)) ShowWindow(handle, SW_RESTORE);
        if (!IsWindowVisible(handle)) ShowWindow(handle, SW_SHOW);
        RECT bounds{};
        if (GetWindowRect(handle, &bounds) && !MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL)) {
            const auto available = QGuiApplication::primaryScreen()->availableGeometry();
            auto frame = window->frameGeometry();
            frame.moveCenter(available.center());
            window->setFramePosition(frame.topLeft());
        }
        window->raise();
        window->requestActivate();
    });
}

}
