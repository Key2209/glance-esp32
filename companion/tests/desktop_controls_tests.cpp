#include "app/DesktopControls.h"
#include <iostream>
#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QThread>

#define CHECK(condition) do { if (!(condition)) { std::cerr << __LINE__ << ": " #condition "\n"; return 1; } } while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto marker = qEnvironmentVariable("GLANCE_TEST_SCENE_MARKER");
    if (!marker.isEmpty()) {
        QFile file(marker);
        return file.open(QIODevice::NewOnly | QIODevice::WriteOnly) ? 0 : 1;
    }
    glance::DesktopSnapshot state;
    const QByteArray prefix = "1234abcd 42";
    CHECK(state.frame(prefix) == "GL1 DESK 1234abcd 42 -1 -1 -1 -1 101 101 101 101 -1 0 0 0 -\n");
    state.sensors = {5000000000LL, 752, 58, 2300};
    state.audio = {100, 0, 101, {QStringLiteral("扬声器"), QStringLiteral("耳机")}, 1};
    state.display.brightness = 95;
    state.scenes = 3;
    const auto frame = state.frame(prefix);
    CHECK(frame.startsWith("GL1 DESK 1234abcd 42 5000000000 752 58 2300 95 100 0 101 1 2 3 "));
    auto fields = frame.trimmed().split(' ');
    CHECK(fields.size() == 17);
    const auto names = QByteArray::fromHex(fields.last());
    CHECK(names == QStringLiteral("扬声器").toUtf8() + '\0' + QStringLiteral("耳机").toUtf8() + '\0');
    int check = 0;
    for (unsigned char byte : names) check = (check * 31 + byte) & 65535;
    CHECK(fields.at(15).toInt() == check);
    state.audio.outputs = {QString(62, 'a') + QStringLiteral("耳机"), QStringLiteral("AB\nCD")};
    fields = state.frame(prefix).trimmed().split(' ');
    CHECK(QByteArray::fromHex(fields.last()) == QByteArray(62, 'a') + '\0' + "AB CD" + '\0');
    CHECK(!glance::DesktopControls::supports("CMD"));
    QTemporaryDir config;
    CHECK(config.isValid());
    app.setOrganizationName("GlanceTests");
    app.setApplicationName("DesktopControls");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, config.path());
    QSettings().setValue("desktop/scene0", QStringList{app.applicationFilePath()});
    glance::DesktopControls desktop;
    CHECK(desktop.command("SCENE", 1, false)() == "UNSUPPORTED");
    CHECK(desktop.command("SCENE", 0, true)() == "UNSUPPORTED");
    desktop.frame(prefix);
    desktop.acknowledge();
    const auto output = config.filePath("started");
    qputenv("GLANCE_TEST_SCENE_MARKER", output.toLocal8Bit());
    CHECK(desktop.command("SCENE", 0, true)() == "OK");
    for (int attempt = 0; attempt < 100 && !QFile::exists(output); ++attempt) QThread::msleep(20);
    CHECK(QFile::exists(output));
    desktop.clearScene(0);
    CHECK(desktop.command("SCENE", 0, true)() == "UNSUPPORTED");
    desktop.resetLink();
    CHECK(desktop.command("OUTPUT", 0, true)() == "UNSUPPORTED");
    return 0;
}
