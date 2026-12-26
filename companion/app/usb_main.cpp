#include "UsbMonitor.h"
#include "adapters/Appearance.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Glance"));
    app.setApplicationName(QStringLiteral("GlanceUsbDebug"));
    QQuickStyle::setStyle(QStringLiteral("Fusion"));
    glance::Appearance appearance;
    glance::UsbMonitor monitor(app.arguments().value(1));
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("companion"), &monitor);
    engine.rootContext()->setContextProperty(QStringLiteral("appearance"), &appearance);
    engine.load(QUrl(QStringLiteral("qrc:/ui/UsbDebug.qml")));
    if (engine.rootObjects().isEmpty()) return 1;
    monitor.start();
    return app.exec();
}
