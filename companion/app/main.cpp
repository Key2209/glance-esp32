#include "AppController.h"
#include "adapters/Appearance.h"
#include "adapters/mock/DemoOptions.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QWindow>

#ifdef Q_OS_WIN
#include "UsbMonitor.h"
#include "WindowRestore.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPainter>
#include <QPainterPath>
#include <QSystemTrayIcon>
#include <cstdio>
#endif

namespace {

QWindow *loadWindow(QQmlApplicationEngine &engine, QObject &companion, glance::Appearance &appearance,
                    glance::DemoOptions *demo, bool startInTray)
{
    auto *context = engine.rootContext();
    context->setContextProperty(QStringLiteral("liveMode"), demo == nullptr);
    context->setContextProperty(QStringLiteral("startInTray"), startInTray);
    context->setContextProperty(QStringLiteral("companion"), &companion);
    context->setContextProperty(QStringLiteral("appearance"), &appearance);
    context->setContextProperty(QStringLiteral("demo"), demo);
    engine.load(QUrl(QStringLiteral("qrc:/ui/Main.qml")));
    return qobject_cast<QWindow *>(engine.rootObjects().value(0));
}

int runDemo()
{
    glance::MockDesktop desktop;
    glance::DemoOptions demo(desktop);
    glance::Appearance appearance;
    glance::AppController controller(desktop);
    QObject::connect(&demo, &glance::DemoOptions::playerOpenChanged,
                     &controller, &glance::AppController::refreshPlayback);

    QQmlApplicationEngine engine;
    if (!loadWindow(engine, controller, appearance, &demo, false)) return 1;
    return QGuiApplication::exec();
}

#ifdef Q_OS_WIN
QIcon glanceIcon()
{
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#5967dc")));
    painter.drawRoundedRect(0, 0, 64, 64, 18, 18);
    painter.translate(8, 8);
    painter.scale(2, 2);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath eye;
    eye.moveTo(2, 12);
    eye.cubicTo(7, 3, 17, 3, 22, 12);
    eye.cubicTo(17, 21, 7, 21, 2, 12);
    eye.addEllipse(QPointF(12, 12), 3, 3);
    painter.drawPath(eye);
    painter.end();
    return QIcon(image);
}

void printDiagnostics(const glance::UsbMonitor &monitor)
{
    QJsonObject state;
    state.insert("host", monitor.directUsb() ? monitor.host() : QStringLiteral("SSH"));
    state.insert("lyricBytes", monitor.lyricBytes());
    state.insert("lyricCheck", monitor.lyricCheck());
    state.insert("lyricChanges", monitor.lyricChanges());
    state.insert("monitorConnected", monitor.monitorConnected());
    state.insert("lyricStatus", monitor.lyricStatus());
    state.insert("lyricWritten", monitor.property("lyricWritten").toBool());
    for (const auto *name : {"down", "up", "gpu", "fan", "brightness", "output", "browser", "game", "music"})
        state.insert(QString::fromLatin1(name), QJsonValue::fromVariant(monitor.desktop()->property(name)));
    state.insert("outputs", int(monitor.desktop()->outputs().size()));
    for (const auto *name : {"status", "confirmed", "latency", "position", "positionMs", "duration", "playing",
                             "lyricStartMs", "lyricEndMs",
                             "volume", "muted", "canSeek", "systemConfirmed", "systemMedia",
                             "mouseBattery", "keyboardBattery", "batteryConfirmed", "desktopConfirmed",
                             "inkConfirmed", "inkBytes",
                             "audioPulses", "lyricPulses",
                             "hasCover", "coversConfirmed", "canToggle", "canPrevious", "canNext",
                             "lyricSource", "musicFrames", "frameBytes", "controlResult", "controlConfirmed"})
        state.insert(QString::fromLatin1(name), QJsonValue::fromVariant(monitor.property(name)));
    const auto line = QJsonDocument(state).toJson(QJsonDocument::Compact) + '\n';
    std::fwrite(line.constData(), 1, size_t(line.size()), stderr);
    std::fflush(stderr);
}

int runLive(QApplication &app, const QCommandLineParser &options)
{
    const QString instanceName = QStringLiteral("GlanceCompanion-USB-") + qEnvironmentVariable("USERNAME");
    QLocalServer instance;
    instance.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalSocket existing;
    existing.connectToServer(instanceName);
    if (existing.waitForConnected(300)) return 0;
    if (!instance.listen(instanceName)) return 2;
    const bool startInTray = options.isSet("tray") && QSystemTrayIcon::isSystemTrayAvailable();
    app.setQuitOnLastWindowClosed(!startInTray);
    glance::UsbMonitor monitor(options.value("ssh"));
    glance::Appearance appearance;
    QQmlApplicationEngine engine;
    auto *window = loadWindow(engine, monitor, appearance, nullptr, startInTray);
    if (!window) return 1;

    QMenu menu;
    QSystemTrayIcon tray(app.windowIcon());
    tray.setToolTip(QStringLiteral("余光 · Glance"));
    const auto restore = [window] { glance::restoreWindow(window); };
    menu.addAction(QStringLiteral("显示余光"), window, restore);
    QObject::connect(&instance, &QLocalServer::newConnection, window, [&instance, restore] {
        while (auto *client = instance.nextPendingConnection()) {
            restore();
            client->deleteLater();
        }
    });
    menu.addSeparator();
    menu.addAction(QStringLiteral("退出"), &app, &QCoreApplication::quit);
    tray.setContextMenu(&menu);
    QObject::connect(&tray, &QSystemTrayIcon::activated, window, [restore](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) restore();
    });
    QObject::connect(&monitor, &glance::UsbMonitor::trayRequested, window, [window, &app] {
        if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
        app.setQuitOnLastWindowClosed(false);
        window->hide();
    });
    tray.show();
    if (options.isSet("diagnostics"))
        QObject::connect(&monitor, &glance::UsbMonitor::changed, window, [&monitor] { printDiagnostics(monitor); });
    monitor.start();
    return app.exec();
}
#endif

}

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
#ifdef Q_OS_WIN
    QApplication app(argc, argv);
    auto uiFont = app.font();
    uiFont.setFamily(QStringLiteral("Microsoft YaHei UI"));
    app.setFont(uiFont);
    app.setWindowIcon(glanceIcon());
#else
    QGuiApplication app(argc, argv);
#endif
    app.setOrganizationName(QStringLiteral("Glance"));
    app.setApplicationName(QStringLiteral("GlanceCompanion"));
    QQuickStyle::setStyle(QStringLiteral("Fusion"));
#ifdef Q_OS_WIN
    QCommandLineParser options;
    options.addHelpOption();
    options.addOption({QStringLiteral("demo"), QStringLiteral("启动模拟模式，不连接设备")});
    options.addOption({QStringLiteral("ssh"), QStringLiteral("通过 Linux 虚拟机转发串口"), QStringLiteral("user@host")});
    options.addOption({QStringLiteral("tray"), QStringLiteral("启动后隐藏到系统托盘")});
    options.addOption({QStringLiteral("diagnostics"), QStringLiteral("向标准错误输出连接和播放统计")});
    options.process(app);
    if (!options.isSet("demo")) return runLive(app, options);
#endif
    return runDemo();
}
