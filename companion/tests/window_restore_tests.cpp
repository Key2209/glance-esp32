#include "app/WindowRestore.h"

#include <QMenu>
#include <QDebug>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QWindow window;
    window.resize(260, 120);
    window.setTitle(QStringLiteral("Glance window restore test"));
    QMenu menu;
    auto *show = menu.addAction(QStringLiteral("Show"), &window, [&] { glance::restoreWindow(&window); });
    const auto check = [&](const char *step) {
        show->trigger();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        const HWND handle = reinterpret_cast<HWND>(window.winId());
        RECT bounds{};
        GetWindowRect(handle, &bounds);
        const bool visible = window.isVisible() && IsWindowVisible(handle) && !IsIconic(handle)
            && MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL) && app.quitOnLastWindowClosed();
        if (!visible)
            qWarning() << step << window.visibility() << window.frameGeometry()
                       << bounds.left << bounds.top << IsWindowVisible(handle) << IsIconic(handle)
                       << app.quitOnLastWindowClosed();
        return visible;
    };

    app.setQuitOnLastWindowClosed(false);
    if (!check("tray startup")) return 1;
    window.showMinimized();
    QCoreApplication::processEvents();
    if (!check("minimize")) return 2;
    app.setQuitOnLastWindowClosed(false);
    window.hide();
    if (!check("hide to tray")) return 3;
    ShowWindow(reinterpret_cast<HWND>(window.winId()), SW_HIDE);
    if (!check("native hide")) return 4;
    window.setPosition(-12000, -12000);
    QCoreApplication::processEvents();
    if (!check("off-screen placement")) return 5;
    return 0;
}
