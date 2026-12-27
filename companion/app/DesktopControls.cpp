#include "DesktopControls.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

namespace glance {
namespace {

QString autoHotkey()
{
    const auto configured = qEnvironmentVariable("GLANCE_AUTOHOTKEY_EXE");
    if (!configured.isEmpty()) return QFileInfo(configured).isAbsolute() && QFileInfo(configured).isFile()
        ? configured : QString{};
    const auto root = qEnvironmentVariable("ProgramFiles") + "/AutoHotkey/";
    for (const auto *name : {"v2/AutoHotkey64.exe", "AutoHotkey.exe"}) {
        if (QFileInfo(root + name).isFile()) return root + name;
    }
    return QStandardPaths::findExecutable("AutoHotkey.exe");
}

bool script(const QString &path)
{
    return path.endsWith(".ahk", Qt::CaseInsensitive);
}

bool validScene(const QStringList &files)
{
    if (files.isEmpty()) return false;
    for (const auto &path : files) {
        const QFileInfo file(path);
        if (!file.isAbsolute() || !file.isFile() ||
            (script(path) ? autoHotkey().isEmpty() : !path.endsWith(".exe", Qt::CaseInsensitive))) return false;
    }
    return true;
}

QString launch(const QStringList &files)
{
    if (!validScene(files)) return "UNSUPPORTED";
    bool started = false;
    for (const auto &path : files) {
        const auto program = script(path) ? autoHotkey() : path;
        const auto arguments = script(path) ? QStringList{path} : QStringList{};
        if (!QProcess::startDetached(program, arguments, QFileInfo(path).absolutePath()))
            return started ? "UNCONFIRMED" : "FAILED";
        started = true;
    }
    return "OK";
}

}

QByteArray DesktopSnapshot::frame(const QByteArray &prefix) const
{
    QByteArray names;
    for (auto name : audio.outputs.mid(0, 8)) {
        name.replace(QRegularExpression("[\\x00-\\x1F\\x7F]"), " ");
        auto bytes = name.toUtf8();
        if (bytes.size() > 63) {
            int limit = 63;
            while (limit && (uchar(bytes.at(limit)) & 0xc0) == 0x80) --limit;
            bytes.truncate(limit);
        }
        names += bytes.isEmpty() ? QByteArray("?") : bytes;
        names += '\0';
    }
    int check = 0;
    for (unsigned char byte : names) check = (check * 31 + byte) & 65535;
    QByteArray fields = "GL1 DESK " + prefix;
    for (qint64 rate : {sensors.down, sensors.up})
        fields += ' ' + QByteArray::number(rate >= 0 && rate <= 999999999999LL ? rate : -1);
    const int count = qMin(8, int(audio.outputs.size()));
    for (int value : {sensors.gpu, sensors.fan, display.brightness, audio.music, audio.browser, audio.game,
                      audio.output >= 0 && audio.output < count ? audio.output : -1, count, scenes, check})
        fields += ' ' + QByteArray::number(value);
    return fields + ' ' + (names.isEmpty() ? QByteArray("-") : names.toHex()) + '\n';
}

DesktopControls::DesktopControls()
{
    QSettings settings;
    games_ = settings.value("desktop/games").toStringList();
    for (int index = 0; index < 2; ++index) {
        scenes_[index] = settings.value(QStringLiteral("desktop/scene%1").arg(index)).toStringList();
        if (validScene(scenes_[index])) state_.scenes |= 1 << index;
    }
    connect(&sensorRead_, &QFutureWatcher<SensorState>::finished, this, [this] {
        sensorAt_.start();
        state_.sensors = sensorRead_.result();
        emit changed();
    });
    connect(&audioRead_, &QFutureWatcher<DesktopAudioState>::finished, this, [this] {
        audioAt_.start();
        const auto sample = audioRead_.result();
        const bool devicesChanged = sample.output != output() || sample.outputs != outputs();
        state_.audio = sample;
        if (devicesChanged) emit outputsChanged();
        emit changed();
    });
    connect(&displayRead_, &QFutureWatcher<DisplayState>::finished, this, [this] {
        if (displayRefreshQueued_) {
            displayRefreshQueued_ = false;
            refreshDisplay();
            return;
        }
        displayAt_.start();
        state_.display = displayRead_.result();
        emit changed();
    });
    connect(&timer_, &QTimer::timeout, this, &DesktopControls::sample);
    timer_.start(1000);
    sample();
}

DesktopControls::~DesktopControls()
{
    timer_.stop();
    sensorRead_.waitForFinished();
    audioRead_.waitForFinished();
    displayRead_.waitForFinished();
}

void DesktopControls::sample()
{
    if (sensorAt_.isValid() && sensorAt_.elapsed() > 3500) state_.sensors = {};
    if (audioAt_.isValid() && audioAt_.elapsed() > 3500) {
        audioAt_.invalidate();
        state_.audio = {};
        emit outputsChanged();
        emit changed();
    }
    if (displayAt_.isValid() && displayAt_.elapsed() > 12000) state_.display = {};
    if (!sensorRead_.isRunning())
        sensorRead_.setFuture(QtConcurrent::run([this] { return sensors_.sample(); }));
    refreshAudio();
    if (!displayAt_.isValid() || displayAt_.elapsed() >= 4500) refreshDisplay();
}

void DesktopControls::refreshAudio()
{
    if (!audioRead_.isRunning())
        audioRead_.setFuture(QtConcurrent::run(&DesktopAudio::read, games_));
}

void DesktopControls::refreshDisplay()
{
    if (!displayRead_.isRunning())
        displayRead_.setFuture(QtConcurrent::run(&DisplayBrightness::read));
}

QStringList DesktopControls::scenes() const
{
    QStringList result;
    for (const auto &files : scenes_) {
        QStringList names;
        for (const auto &file : files) names.append(QFileInfo(file).fileName());
        result.append(names.join(QStringLiteral("、")));
    }
    return result;
}

void DesktopControls::saveConfig()
{
    ++config_;
    QSettings settings;
    settings.setValue("desktop/games", games_);
    state_.scenes = 0;
    feedback_.clear();
    for (int index = 0; index < 2; ++index) {
        settings.setValue(QStringLiteral("desktop/scene%1").arg(index), scenes_[index]);
        if (validScene(scenes_[index])) state_.scenes |= 1 << index;
        else if (!scenes_[index].isEmpty()) feedback_ = tr("请检查场景文件及 AutoHotkey 安装路径");
    }
    refreshAudio();
    emit changed();
}

void DesktopControls::chooseScene(int index)
{
    if (index < 0 || index > 1) return;
    auto files = QFileDialog::getOpenFileNames(nullptr, tr("选择应用或脚本，可多选"), {},
                                              tr("应用和 AutoHotkey 脚本 (*.exe *.ahk)"));
    if (files.isEmpty()) return;
    files.removeDuplicates();
    if (!validScene(files)) {
        feedback_ = tr("无法使用所选文件，运行 .ahk 需先安装 AutoHotkey");
        emit changed();
        return;
    }
    scenes_[index] = files;
    saveConfig();
}

void DesktopControls::clearScene(int index)
{
    if (index < 0 || index > 1) return;
    scenes_[index].clear();
    saveConfig();
}

void DesktopControls::chooseGames()
{
    const auto files = QFileDialog::getOpenFileNames(nullptr, tr("选择游戏程序，可多选"), {}, tr("游戏程序 (*.exe)"));
    if (files.isEmpty()) return;
    games_.clear();
    for (const auto &file : files) games_.append(QFileInfo(file).fileName().toLower());
    games_.removeDuplicates();
    saveConfig();
}

void DesktopControls::clearGames()
{
    games_.clear();
    saveConfig();
}

bool DesktopControls::supports(const QString &verb)
{
    return verb == "BRIGHT" || verb == "OUTPUT" || verb == "SCENE" ||
           verb == "MUSICVOL" || verb == "WEBVOL" || verb == "GAMEVOL";
}

void DesktopControls::execute(const QString &verb, int value)
{
    if (supports(verb)) emit requested(verb, value);
}

std::function<QString()> DesktopControls::command(const QString &verb, int value, bool fromBoard)
{
    active_ = verb;
    feedback_.clear();
    emit changed();
    const auto &snapshot = fromBoard ? confirmed_ : state_;
    const auto unavailable = [] { return QStringLiteral("UNSUPPORTED"); };
    if (fromBoard && (!confirmedAt_.isValid() || confirmedAt_.elapsed() > 5000 || config_ != confirmedConfig_))
        return unavailable;
    if (verb == "SCENE") {
        if (value < 0 || value > 1 || !(snapshot.scenes & (1 << value))) return unavailable;
        return [files = scenes_[value]] { return launch(files); };
    }
    if ((verb == "MUSICVOL" && snapshot.audio.music > 100) ||
        (verb == "WEBVOL" && snapshot.audio.browser > 100) ||
        (verb == "GAMEVOL" && snapshot.audio.game > 100)) return unavailable;
    if (verb == "BRIGHT")
        return [value, display = snapshot.display] { return DisplayBrightness::execute(value, display); };
    return [verb, value, games = games_, outputs = snapshot.audio.outputs] {
        return DesktopAudio::execute(verb, value, games, outputs);
    };
}

void DesktopControls::finished(const QString &result)
{
    if (active_ == "BRIGHT") {
        if (displayRead_.isRunning()) displayRefreshQueued_ = true;
        else refreshDisplay();
    } else if (active_ != "SCENE") refreshAudio();
    feedback_ = result == "OK" ? (active_ == "SCENE" ? tr("已启动场景") : tr("已更新")) :
                result == "NO_PLAYER" ? tr("未找到应用音频，请先播放声音") :
                result == "UNCONFIRMED" ? tr("无法确认结果，请检查当前状态") :
                result == "BUSY" ? tr("正在处理上一个请求") : tr("操作未完成，请检查设备或配置");
    active_.clear();
    emit changed();
}

QByteArray DesktopControls::frame(const QByteArray &prefix)
{
    sent_ = state_;
    sentConfig_ = config_;
    return sent_.frame(prefix);
}

void DesktopControls::acknowledge()
{
    confirmed_ = sent_;
    confirmedConfig_ = sentConfig_;
    confirmedAt_.start();
}

void DesktopControls::resetLink()
{
    confirmedAt_.invalidate();
    sent_ = confirmed_ = {};
}

}
