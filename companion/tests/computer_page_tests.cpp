#include "adapters/Appearance.h"
#include "app/UsbMonitor.h"
#include <QApplication>
#include <QEventLoop>
#include <QFont>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    application.setOrganizationName("Glance");
    application.setApplicationName("GlanceComputerPageTest");
    application.setFont(QFont(QStringLiteral("Microsoft YaHei UI")));
    QQuickStyle::setStyle("Fusion");
    glance::UsbMonitor monitor({});
    glance::Appearance appearance;
    QQmlApplicationEngine engine;
    bool error = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &application, [&](const QList<QQmlError> &warnings) {
        for (const auto &warning : warnings)
            if (warning.url().toString().contains("ComputerPage.qml")) error = true;
    });
    auto *context = engine.rootContext();
    context->setContextProperty("liveMode", true);
    context->setContextProperty("startInTray", false);
    context->setContextProperty("companion", &monitor);
    context->setContextProperty("appearance", &appearance);
    context->setContextProperty("demo", static_cast<QObject *>(nullptr));
    engine.load(QUrl("qrc:/ui/Main.qml"));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window) return 1;
    window->setProperty("pageIndex", 2);
    auto *page = window->findChild<QObject *>("computerPage");
    if (!page) return 2;
    const bool capture = application.arguments().contains("--capture");
    for (const auto &size : {QSize(1120, 760), QSize(900, 620)}) {
        window->resize(size);
        for (bool controls : {false, true}) {
            if (!page->setProperty("controls", controls)) return 3;
            QEventLoop loop;
            QTimer::singleShot(capture ? 1350 : 200, &loop, &QEventLoop::quit);
            loop.exec();
            const auto image = window->grabWindow();
            if (image.isNull() || error) return 4;
            if (capture && !image.save(QStringLiteral("qt-%1-%2.png").arg(size.width()).arg(controls))) return 5;
        }
    }
    return 0;
}
