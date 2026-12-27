#include "UsbMonitor.h"
#include "MediaKey.h"
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSerialPortInfo>
#include <QSettings>
#include <QtMath>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

namespace glance {
namespace {

const auto startupKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
const auto startupName = QStringLiteral("GlanceCompanion");

QString startupCommand()
{
    return QStringLiteral("\"%1\" --tray").arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
}

QByteArray field(QString value, int limit)
{
    value.replace(QRegularExpression("[\\x00-\\x1F\\x7F]"), " ");
    auto bytes = value.toUtf8();
    if (bytes.size() > limit) {
        while (limit && (uchar(bytes.at(limit)) & 0xc0) == 0x80) --limit;
        bytes.truncate(limit);
    }
    return bytes + '\0';
}

unsigned checksum(const QByteArray &payload)
{
    unsigned result = 0;
    for (unsigned char byte : payload) result = (result * 31 + byte) & 65535;
    return result;
}

MediaSample sampleMusic(Smtc *client, const QString &folder, bool preferQQ)
{
    MediaSample sample;
    sample.media = client->sample(preferQQ);
    auto &media = sample.media;
    if (media.title.isEmpty()) return sample;
    if (media.duration > 0)
        sample.localLines = Lyrics::localTimeline(media.title, media.artist, folder);
    return sample;
}

QString feedbackFor(const QString &result)
{
    if (result == "OK") return {};
    if (result == "UNCONFIRMED") return QObject::tr("暂时无法确认操作结果");
    if (result == "BUSY") return QObject::tr("正在处理上一个请求");
    if (result == "NO_PLAYER") return QObject::tr("当前媒体已更换或不可用");
    if (result == "UNSUPPORTED") return QObject::tr("当前无法执行此操作");
    return QObject::tr("操作未完成，请重试");
}

}

void MediaSample::selectLocalLine(int elapsedMs)
{
    media.advance(elapsedMs);
    line = Lyrics::at(localLines, media.positionMs, QStringLiteral("本地 LRC"), media.durationMs);
    localLines.clear();
}

int MediaSample::nextDelay() const
{
    if (!media.playing || line.nextMs <= media.positionMs ||
        (media.durationMs && line.nextMs > media.durationMs)) return -1;
    const auto delay = (line.nextMs - media.positionMs) / media.rate;
    return qBound(15, qCeil(qMin(delay, 65535000.0)), 65535000);
}

void MediaSample::compensateAck(int elapsedMs)
{
    int limit = media.position * 1000 + 999;
    if (line.endMs) limit = qMin(limit, line.endMs);
    media.advance(elapsedMs, limit);
}

void MediaSample::prepareLyric()
{
    auto bytes = field(line.text, 384);
    bytes.chop(1);
    line.text = QString::fromUtf8(bytes).trimmed();
    const int count = int(line.text.toUcs4().size());
    if (!count || line.offsets.size() < count || line.startMs > media.positionMs || line.endMs < media.positionMs) {
        line.startMs = line.endMs = 0;
        line.offsets.clear();
    } else {
        line.offsets.resize(count);
    }
}

QByteArray MediaSample::syncFrame(const QByteArray &prefix) const
{
    auto payload = field(line.previous, 192) + field(line.next, 192);
    for (quint16 offset : line.offsets) {
        payload.append(char(offset & 255));
        payload.append(char(offset >> 8));
    }
    return "GL1 SYNC " + prefix + ' ' + QByteArray::number(media.positionMs) + ' ' +
           QByteArray::number(line.startMs) + ' ' + QByteArray::number(line.endMs) + ' ' +
           media.art.base + ' ' + media.art.accent + ' ' + QByteArray::number(checksum(payload)) +
           ' ' + payload.toHex() + '\n';
}

QVariantList UsbMonitor::lyricOffsets() const
{
    QVariantList result;
    result.reserve(current_.line.offsets.size());
    for (quint16 offset : current_.line.offsets) result.append(int(offset));
    return result;
}

UsbMonitor::UsbMonitor(QString host) : host_(std::move(host))
{
    const auto fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/MaShanZheng-Regular.ttf"));
    if (fontId >= 0) inkFamily_ = QFontDatabase::applicationFontFamilies(fontId).value(0);
    connect(&inkRender_, &QFutureWatcher<InkMask>::finished, this, &UsbMonitor::inkReady);
    QSettings settings;
    binding_ = settings.value("usb/serial").toString();
    launchAtLogin_ = QSettings(startupKey, QSettings::NativeFormat).value(startupName).toString() == startupCommand();
    lyricsFolder_ = qEnvironmentVariable("GLANCE_LYRICS_DIR", settings.value("media/folder",
        QStandardPaths::writableLocation(QStandardPaths::MusicLocation)).toString());
    onlineLyrics_ = qEnvironmentVariableIsSet("GLANCE_ONLINE_LYRICS")
        ? qEnvironmentVariableIntValue("GLANCE_ONLINE_LYRICS") == 1 : settings.value("media/onlineLyrics", true).toBool();
    preferQQ_ = settings.value("media/preferQQ", true).toBool();
    const auto requestedPort = qEnvironmentVariable("GLANCE_MONITOR_PORT").toUShort();
    if (requestedPort) monitorPort_ = requestedPort;
    monitorEnabled_ = qEnvironmentVariableIsSet("GLANCE_MONITOR_PORT")
        ? requestedPort != 0 : settings.value("media/monitor", false).toBool();
    lyricTimer_.setSingleShot(true);
    nextLine_.setSingleShot(true);
    nextLine_.setTimerType(Qt::PreciseTimer);
    mediaChange_.setSingleShot(true);
    connect(&smtc_, &Smtc::mediaChanged, this, [this] {
        if (!mediaChange_.isActive()) mediaChange_.start(45);
    }, Qt::QueuedConnection);
    connect(&mediaChange_, &QTimer::timeout, this, &UsbMonitor::refreshMedia);
    connect(&online_, &QqLyrics::changed, this, [this] {
        nextLine_.start(30);
        emit changed();
    });
    connect(&nextLine_, &QTimer::timeout, this, &UsbMonitor::refreshMedia);
    connect(&lyricWatcher_, &QFileSystemWatcher::fileChanged, this, &UsbMonitor::scheduleLyrics);
    connect(&feed_, &MonitorFeed::changed, this, [this] {
        scheduleLyrics();
        emit changed();
    });
    connect(&lyricTimer_, &QTimer::timeout, this, [this] {
        if (processing_ || !expected_.isEmpty() || !expectedMusic_.isEmpty() ||
            !hasPlayer() || !current_.media.qq() || lyricSource() == QStringLiteral("本地 LRC")) return;
        const auto next = externalLine(current_.media);
        if (next.source == lyricSource() && next.text == lyric() &&
            next.startMs == lyricStartMs() && next.endMs == lyricEndMs()) return;
        if (fresh()) tick();
        else sendMusic();
    });
    liveFile_.setPath(qEnvironmentVariable("GLANCE_LYRIC_FILE", settings.value("media/lyricFile").toString()));
    lyricWritten_ = output_.publish({}, lyricFile());
    if (monitorEnabled_) feed_.setPort(monitorPort_);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&desktop_, &DesktopControls::requested, this, [this](const QString &verb, int value) {
        control(verb, 0, value);
    });
    connect(&batteryRead_, &QFutureWatcher<PeripheralBattery>::finished, this, [this] {
        batteryAt_.start();
        batteries_ = batteryRead_.result();
        readingBatteries_ = false;
        emit batteriesChanged();
    });
    connect(&batteryTimer_, &QTimer::timeout, this, &UsbMonitor::refreshBatteries);
    batteryTimer_.start(30000);
    refreshBatteries();
    connect(&audioRead_, &QFutureWatcher<AudioState>::finished, this, [this] {
        audioAt_.start();
        const auto latest = audioRead_.result();
        if (latest.volume == audio_.volume && latest.muted == audio_.muted) return;
        audio_ = latest;
        emit changed();
    });
    connect(&localTimer_, &QTimer::timeout, this, [this] {
        if (batteryAt_.isValid() && batteryAt_.elapsed() > 45000) {
            batteryAt_.invalidate();
            batteries_ = {};
            emit batteriesChanged();
        }
        refreshAudio();
        if (!fresh()) sendMusic();
    });
    localTimer_.start(1000);
    cueTimer_.setInterval(40);
    connect(&cueTimer_, &QTimer::timeout, this, [this] {
        if (!playing() || (lastAudioPulse_.isValid() && lastAudioPulse_.elapsed() < 1600) ||
            lastMusic_.elapsed() > 1600) return;
        const int offset = positionMs() - lyricStartMs() + int(lastMusic_.elapsed());
        const int strength = lyricAccent(current_.line.offsets, offset, lyricEndMs() - lyricStartMs());
        if (strength) sendPulse(strength, false);
    });
    connect(this, &UsbMonitor::changed, this, [this] {
        pulse_.setActive(playing() && current_.media.qq());
        const bool timed = playing() && !current_.line.offsets.isEmpty();
        if (timed && !cueTimer_.isActive()) cueTimer_.start();
        else if (!timed) cueTimer_.stop();
    });
    connect(&pulse_, &MusicPulse::pulse, this, [this](int strength) {
        if (!playing() || !current_.media.qq()) return;
        lastAudioPulse_.start();
        sendPulse(strength, true);
    }, Qt::QueuedConnection);
    refreshAudio();
    connect(&timer_, &QTimer::timeout, this, &UsbMonitor::tick);
    connect(&serial_, &QSerialPort::readyRead, this, &UsbMonitor::receive);
    connect(&serial_, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (error == QSerialPort::ResourceError || error == QSerialPort::ReadError ||
            error == QSerialPort::WriteError) {
            const auto session = tag_;
            QTimer::singleShot(0, this, [this, session] {
                if (running() && session == tag_) reset(tr("USB 已断开，正在等待重新接入"));
            });
        }
    });
    connect(&ssh_, &QProcess::readyReadStandardOutput, this, &UsbMonitor::receive);
    connect(&ssh_, &QProcess::readyReadStandardError, this, [this] { ssh_.readAllStandardError(); });
    connect(&ssh_, &QProcess::started, this, [this] {
        if (running() && !tag_.isEmpty()) write("GL1 HELLO " + tag_ + '\n');
    });
    connect(&ssh_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [this](int, QProcess::ExitStatus) {
            if (running() && !tag_.isEmpty()) reset(tr("转发已断开，检查虚拟机及 USB，正在重试"));
        });
    connect(&capture_, &QFutureWatcher<MediaSample>::finished, this, &UsbMonitor::musicReady);
    connect(&command_, &QFutureWatcher<QString>::finished, this, [this] {
        controlling_ = false;
        if (desktopCommand_) desktop_.finished(command_.result());
        if (!commandId_ || (commandTag_ == tag_ && fresh())) {
            controlResult_ = command_.result();
            if (!desktopCommand_) feedback_ = feedbackFor(controlResult_);
            if (commandId_) result(commandId_, controlResult_);
        }
        if (queuedSeek_ >= 0) {
            const int target = queuedSeek_;
            queuedSeek_ = -1;
            control("SEEK", queuedSeekId_, target);
        } else if (audioCommand_) {
            refreshAudio();
        } else {
            mediaChange_.stop();
            refreshMedia();
        }
        emit changed();
    });
}

UsbMonitor::~UsbMonitor()
{
    stop();
    localTimer_.stop();
    batteryTimer_.stop();
    batteryRead_.waitForFinished();
    inkRender_.waitForFinished();
    audioRead_.waitForFinished();
    command_.waitForFinished();
    capture_.waitForFinished();
    output_.publish({}, lyricFile());
}

void UsbMonitor::refreshBatteries()
{
    if (readingBatteries_) return;
    readingBatteries_ = true;
    batteryRead_.setFuture(QtConcurrent::run(&PeripheralBattery::read));
    emit batteriesChanged();
}

void UsbMonitor::refreshAudio()
{
    if (!audioRead_.isRunning())
        audioRead_.setFuture(QtConcurrent::run(&SystemAudio::read));
}

QString UsbMonitor::host() const
{
    if (!host_.isEmpty()) return host_;
    return serial_.isOpen() ? serial_.portName() + QStringLiteral(" · USB") : tr("USB 自动识别");
}

QString UsbMonitor::connectionText() const
{
    return fresh() ? tr("已连接") : !running() ? tr("已断开") :
           ready_ ? tr("正在同步") : tr("等待设备");
}

bool UsbMonitor::launchAtLogin() const
{
    return launchAtLogin_;
}

void UsbMonitor::setLaunchAtLogin(bool enabled)
{
    if (!directUsb() || enabled == launchAtLogin_) return;
    QSettings startup(startupKey, QSettings::NativeFormat);
    if (enabled) startup.setValue(startupName, startupCommand());
    else if (startup.value(startupName).toString() == startupCommand()) startup.remove(startupName);
    startup.sync();
    launchAtLogin_ = startup.value(startupName).toString() == startupCommand();
    startupError_ = startup.status() == QSettings::NoError && launchAtLogin_ == enabled
        ? QString{} : tr("无法更新 Windows 登录启动项");
    emit startupChanged();
}

void UsbMonitor::forgetDevice()
{
    if (!directUsb()) return;
    stop();
    binding_.clear();
    QSettings().remove("usb/serial");
    status_ = tr("已移除串口记录，连接目标开发板后请开启自动连接");
    emit changed();
}

void UsbMonitor::setOnlineLyrics(bool enabled)
{
    if (onlineLyrics_ == enabled) return;
    onlineLyrics_ = enabled;
    QSettings().setValue("media/onlineLyrics", enabled);
    if (!enabled) online_.reset();
    nextLine_.start(30);
    emit changed();
}

void UsbMonitor::setPreferQQ(bool enabled)
{
    if (preferQQ_ == enabled) return;
    preferQQ_ = enabled;
    QSettings().setValue("media/preferQQ", enabled);
    captureTag_.clear();
    emit changed();
}

void UsbMonitor::chooseLyricsFolder()
{
    const auto folder = QFileDialog::getExistingDirectory(nullptr, tr("选择 LRC 歌词目录"), lyricsFolder_);
    if (folder.isEmpty()) return;
    lyricsFolder_ = folder;
    QSettings().setValue("media/folder", folder);
    captureTag_.clear();
    emit changed();
}

void UsbMonitor::scheduleLyrics()
{
    if (!lyricTimer_.isActive()) lyricTimer_.start(80);
}

void UsbMonitor::setMonitorEnabled(bool enabled)
{
    if (enabled == monitorEnabled_) return;
    monitorEnabled_ = enabled;
    QSettings().setValue("media/monitor", enabled);
    feed_.setPort(enabled ? monitorPort_ : 0);
    emit changed();
}

void UsbMonitor::chooseLyricFile()
{
    const auto path = QFileDialog::getOpenFileName(nullptr, tr("选择当前一句歌词文件"), lyricFile(),
                                                    tr("文本文件 (*.txt)"));
    if (!path.isEmpty()) setLyricFile(path);
}

void UsbMonitor::clearLyricFile()
{
    setLyricFile({});
}

void UsbMonitor::setLyricFile(const QString &path)
{
    if (!lyricWatcher_.files().isEmpty()) lyricWatcher_.removePaths(lyricWatcher_.files());
    liveFile_.setPath(path);
    QSettings().setValue("media/lyricFile", path);
    scheduleLyrics();
    emit changed();
}

LyricLine UsbMonitor::externalLine(const NowPlaying &media)
{
    const bool eligible = media.qq() && !media.title.isEmpty();
    if (!lyricFile().isEmpty() && lyricWatcher_.files().isEmpty() && QFileInfo(lyricFile()).isFile())
        lyricWatcher_.addPath(lyricFile());
    const auto track = eligible ? media.title + QChar::Null + media.artist + QChar::Null + media.album : QString{};
    const auto file = liveFile_.current(track, media.playing);
    if (!eligible) return {};
    const auto feed = feed_.current(media.title, media.artist);
    return feed.source.isEmpty() ? file : feed;
}

void UsbMonitor::start()
{
    if (running()) return;
    if (!host_.isEmpty() && !QRegularExpression("^[a-zA-Z0-9_][a-zA-Z0-9_.@-]*$").match(host_).hasMatch()) {
        reset(tr("请指定有效的 SSH 目标"));
        return;
    }
    usage_ = Usage{};
    usage_.sample();
    timer_.start(1000);
    tick();
}

void UsbMonitor::openLink()
{
    if (ssh_.state() != QProcess::NotRunning) return;
    if (host_.isEmpty()) {
        QList<QSerialPortInfo> ports;
        for (const auto &port : QSerialPortInfo::availablePorts()) {
            if (port.vendorIdentifier() == 0x1a86 && port.productIdentifier() == 0x55d3 &&
                !port.serialNumber().isEmpty() && (binding_.isEmpty() || port.serialNumber() == binding_))
                ports.append(port);
        }
        if (ports.size() != 1) {
            status_ = ports.isEmpty() ? tr("等待开发板 USB 串口接入") : tr("检测到多个 CH343，请仅保留目标设备");
            emit changed();
            return;
        }
        candidate_ = ports.first().serialNumber();
        serial_.setPort(ports.first());
        serial_.setBaudRate(921600);
        serial_.setReadBufferSize(8192);
        if (!serial_.open(QIODevice::ReadWrite)) {
            status_ = tr("无法打开 %1，请检查串口占用，正在重试").arg(serial_.portName());
            emit changed();
            return;
        }
    }
    tag_ = QByteArray::number(QRandomGenerator::global()->generate(), 16).rightJustified(8, '0');
    lastAck_.start();
    status_ = tr("等待开发板握手");
    if (!host_.isEmpty()) {
        identified_ = true;
        ssh_.start(qEnvironmentVariable("SystemRoot") + "/System32/OpenSSH/ssh.exe",
                   {"-T", "-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes",
                    "-o", "ConnectTimeout=5", host_,
                    "python3 -u ~/esp/v555/bs/glance/tools/usb_metrics.py"});
    }
    emit changed();
}

void UsbMonitor::write(const QByteArray &frame)
{
    if (serial_.isOpen()) serial_.write(frame);
    else if (ssh_.state() == QProcess::Running) ssh_.write(frame);
}

void UsbMonitor::tick()
{
    if (!running()) return;
    if (tag_.isEmpty()) {
        openLink();
        return;
    }
    if (lastAck_.elapsed() > (ready_ ? 5000 : 10000)) {
        reset(ready_ ? tr("连接中断，正在重连") : tr("等待设备响应，正在重试"));
        return;
    }
    if (!ready_) {
        if (identified_) write("GL1 HELLO " + tag_ + '\n');
        return;
    }
    if (!current_.media.title.isEmpty() && lastMusic_.elapsed() > 5000) {
        current_ = {};
        musicStatus_ = tr("曲目信息已过期");
        emit changed();
    }
    auto value = usage_.sample();
    if (!value || !expected_.isEmpty()) return;
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(value->sampledAt.time_since_epoch());
    const auto stamp = QDateTime::fromMSecsSinceEpoch(ms.count()).toString("HH:mm:ss").toLatin1();
    const auto fields = tag_ + ' ' + QByteArray::number(++sequence_) + ' ' +
        QByteArray::number(value->cpuPercent) + ' ' + QByteArray::number(value->memoryPercent) + ' ' + stamp;
    expected_ = "GL1 ACK " + fields;
    sentAt_.start();
    write("GL1 M " + fields + "\n");
}

void UsbMonitor::refreshMedia()
{
    if (controlling_ && !audioCommand_) return;
    if (processing_ || !expectedMusic_.isEmpty()) {
        mediaChange_.start(25);
        return;
    }
    if (!fresh()) sendMusic();
    else if (expected_.isEmpty()) tick();
}

void UsbMonitor::sendMusic()
{
    if (processing_ || (controlling_ && !audioCommand_)) return;
    processing_ = true;
    discardCapture_ = false;
    captureTag_ = tag_;
    captureSequence_ = sequence_;
    capture_.setFuture(QtConcurrent::run(sampleMusic, &smtc_, lyricsFolder_, preferQQ_));
}

void UsbMonitor::musicReady()
{
    processing_ = false;
    if (discardCapture_ || captureTag_ != tag_) return;
    if (captureSequence_ != sequence_) {
        if (fresh() && expected_.isEmpty()) sendMusic();
        return;
    }
    auto sample = capture_.result();
    const auto external = externalLine(sample.media);
    const auto elapsed = sample.media.sampledAt.isValid() ? sample.media.sampledAt.restart() : 0;
    sample.selectLocalLine(int(qMin<qint64>(elapsed, 65535000)));
    if (sample.line.source.isEmpty()) sample.line = external;
    const auto &track = sample.media;
    if (onlineLyrics_ && track.qq() && sample.line.source.isEmpty()) {
        sample.line = online_.current(track.title, track.artist, track.album, track.positionMs, track.duration);
    } else {
        online_.reset();
    }
    nextLine_.stop();
    const auto delay = sample.nextDelay();
    if (delay > 0) nextLine_.start(delay);
    sample.prepareLyric();
    lyricWritten_ = output_.publish(sample.line.text, lyricFile());
    if (!fresh()) {
        current_ = std::move(sample);
        lastMusic_.start();
        emit changed();
        return;
    }
    pending_ = std::move(sample);
    const auto &media = pending_.media;
    const bool present = !media.title.isEmpty();
    pendingLyric_ = present ? field(pending_.line.text, 384) : QByteArray{};
    const auto payload = present ? field(media.title, 95) + field(media.artist, 71) + pendingLyric_
                                 : QByteArray{};
    const auto check = checksum(payload);
    pendingSequence_ = sequence_;
    const auto prefix = tag_ + ' ' + QByteArray::number(sequence_);
    expectedMusic_ = "GL1 MUSIC " + prefix + ' ' + QByteArray::number(check);
    QByteArray frame = present ? "GL1 TEXT " + prefix : "GL1 SONG " + prefix + " 0";
    frame += ' ' + QByteArray::number(media.position) + ' ' + QByteArray::number(media.duration) +
             (media.playing ? " 1 " : " 0 ") + QByteArray::number(check) + ' ' + payload.toHex() + '\n';
    pendingSize_ = int(frame.size());
    write(frame);
}

void UsbMonitor::sendPulse(int strength, bool fromAudio)
{
    if (lastPulse_.isValid() && lastPulse_.elapsed() < (fromAudio ? 201 : 360)) return;
    lastPulse_.start();
    if (fromAudio) ++audioPulses_;
    else ++lyricPulses_;
    emit musicPulse(strength);
}

void UsbMonitor::resetInk()
{
    inkPrefix_.clear();
    inkExpected_.clear();
    inkFlags_ = 0;
    inkRequested_ = false;
}

void UsbMonitor::sendInk()
{
    if (inkRendering_ || !inkExpected_.isEmpty() || !fresh() || inkPrefix_.isEmpty()) return;
    while (inkFlags_) {
        const int bit = (inkFlags_ & 2) ? 2 : (inkFlags_ & 1) ? 1 : 4;
        inkFlags_ &= ~bit;
        inkRole_ = bit == 1 ? 'T' : bit == 2 ? 'L' : 'N';
        inkText_ = bit == 1 ? field(current_.media.title, 95) :
                   bit == 2 ? field(current_.line.text, 384) : field(current_.line.next, 192);
        inkText_.chop(1);
        const auto text = QString::fromUtf8(inkText_);
        if (text.trimmed().isEmpty() || text.toUcs4().size() > 34) continue;
        inkJob_ = inkPrefix_;
        inkRendering_ = true;
        inkRender_.setFuture(QtConcurrent::run([text, title = bit == 1, family = inkFamily_] {
            return renderInk(text, title, family);
        }));
        break;
    }
}

void UsbMonitor::inkReady()
{
    inkRendering_ = false;
    const auto mask = inkRender_.result();
    if (inkJob_ != inkPrefix_ || !fresh() || mask.runs.isEmpty() || mask.runs.size() > 15000) {
        sendInk();
        return;
    }
    const QByteArray prefix = inkJob_ + ' ' + inkRole_ + ' ';
    const auto key = QByteArray::number(checksum(inkText_));
    const QByteArray frame = "GL1 INK " + prefix + QByteArray::number(mask.width) + ' ' +
        QByteArray::number(mask.height) + ' ' + QByteArray::number(mask.split) + ' ' +
        key + ' ' + QByteArray::number(checksum(mask.runs)) + ' ' + mask.runs.toHex() + '\n';
    inkExpected_ = "GL1 INKACK " + prefix + key;
    inkBytes_ += int(frame.size());
    write(frame);
}

void UsbMonitor::receive()
{
    input_ += host_.isEmpty() ? serial_.readAll() : ssh_.readAllStandardOutput();
    int end;
    while ((end = int(input_.indexOf('\n'))) >= 0) {
        const auto line = input_.left(end).trimmed();
        input_.remove(0, end + 1);
        if (running() && !tag_.isEmpty() && line.size() < 128) handle(line);
    }
    if (input_.size() > 4096) input_.clear();
}

void UsbMonitor::handle(const QByteArray &line)
{
    if (!ready_ && line == "GL1 DEVICE GLANCE-P4" && serial_.isOpen()) {
        identified_ = true;
        write("GL1 HELLO " + tag_ + '\n');
    } else if (identified_ && !ready_ && line == "GL1 READY " + tag_) {
        ready_ = true;
        if (serial_.isOpen() && binding_.isEmpty()) {
            binding_ = candidate_;
            QSettings().setValue("usb/serial", binding_);
        }
        lastAck_.restart();
        status_ = tr("正在同步电脑状态");
        emit changed();
        tick();
    } else if (ready_ && !expectedMusic_.isEmpty() && line == expectedMusic_) {
        resetInk();
        expectedMusic_.clear();
        current_ = std::move(pending_);
        if (current_.media.sampledAt.isValid())
            current_.compensateAck(int(current_.media.sampledAt.elapsed()));
        if (!pendingLyric_.isEmpty()) pendingLyric_.chop(1);
        if (lastLyric_ != pendingLyric_) ++lyricChanges_;
        lastLyric_ = pendingLyric_;
        lyricBytes_ = int(lastLyric_.size());
        lyricCheck_ = int(checksum(lastLyric_));
        frameBytes_ = pendingSize_;
        ++musicFrames_;
        lastMusic_.start();
        expectedNeed_.clear();
        expectedJpeg_.clear();
        if (hasPlayer()) {
            const auto prefix = tag_ + ' ' + QByteArray::number(pendingSequence_);
            const auto &media = current_.media;
            if (!media.art.pixels.isEmpty()) {
                expectedNeed_ = "GL1 NEED " + prefix + ' ' + media.art.id;
                expectedJpeg_ = "GL1 NEEDJ " + prefix + ' ' + media.art.id;
            }
            write(current_.syncFrame(prefix));
            write("GL1 CAPS " + prefix + ' ' + QByteArray::number(media.flags) + ' ' + media.art.id + '\n');
            if (!inkFamily_.isEmpty()) {
                inkPrefix_ = prefix;
                write("GL1 INKQ " + prefix + '\n');
            }
        }
        musicStatus_ = !hasPlayer() ? tr("未检测到当前歌曲") :
                       !lyricSource().isEmpty() ? lyricSource() : tr("仅曲目信息");
        emit changed();
    } else if (fresh() && !inkPrefix_.isEmpty() && !inkRequested_ &&
               line.startsWith("GL1 INKREQ " + inkPrefix_ + ' ') && line.size() == inkPrefix_.size() + 13 &&
               line.back() >= '0' && line.back() <= '7') {
        inkRequested_ = true;
        inkFlags_ = line.back() - '0';
        sendInk();
    } else if (fresh() && !inkExpected_.isEmpty() && line == inkExpected_) {
        inkExpected_.clear();
        ++inkConfirmed_;
        sendInk();
    } else if (fresh() && hasPlayer() && !expectedNeed_.isEmpty() &&
               (line == expectedNeed_ || (!expectedJpeg_.isEmpty() && line == expectedJpeg_))) {
        const auto suffix = expectedNeed_.mid(9);
        const auto &art = current_.media.art;
        const bool jpeg = line == expectedJpeg_ && !art.jpeg.isEmpty();
        expectedJpeg_.clear();
        if (!jpeg) expectedNeed_.clear();
        const auto &pixels = jpeg ? art.jpeg : art.pixels;
        expectedArt_ = "GL1 ARTACK " + suffix;
        write((jpeg ? "GL1 ARTJ " : "GL1 ART ") + suffix + ' ' + QByteArray::number(checksum(pixels)) +
              ' ' + pixels.toHex() + '\n');
    } else if (fresh() && !expectedArt_.isEmpty() && line == expectedArt_) {
        if (expectedArt_ == "GL1 ARTACK " + expectedNeed_.mid(9)) expectedNeed_.clear();
        expectedArt_.clear();
        ++coversConfirmed_;
        emit changed();
    } else if (ready_ && !expectedDesktop_.isEmpty() && line == expectedDesktop_) {
        expectedDesktop_.clear();
        desktop_.acknowledge();
        ++desktopConfirmed_;
        emit changed();
    } else if (ready_ && !expectedBattery_.isEmpty() && line == expectedBattery_) {
        expectedBattery_.clear();
        ++batteryConfirmed_;
    } else if (ready_ && !expectedSystem_.isEmpty() && line == expectedSystem_) {
        expectedSystem_.clear();
        ++systemConfirmed_;
        emit changed();
    } else if (ready_ && !expected_.isEmpty() && line == expected_) {
        const auto parts = line.split(' ');
        expected_.clear();
        latency_ = int(sentAt_.elapsed());
        lastAck_.restart();
        ++confirmed_;
        cpu_.append(parts.at(4).toInt());
        memory_.append(parts.at(5).toInt());
        stamp_ = QString::fromLatin1(parts.at(6));
        if (cpu_.size() > 60) {
            cpu_.removeFirst();
            memory_.removeFirst();
        }
        status_ = tr("已连接 Glance P4");
        const QByteArray prefix = tag_ + ' ' + parts[3];
        expectedSystem_ = "GL1 SYSACK " + prefix;
        const AudioState audio = audioAt_.isValid() && audioAt_.elapsed() <= 3000 ? audio_ : AudioState{};
        write("GL1 SYS " + prefix + ' ' + QByteArray::number(audio.volume) +
              (audio.muted ? " 1 " : " 0 ") + QByteArray::number(QDateTime::currentSecsSinceEpoch()) + '\n');
        expectedBattery_ = "GL1 BATACK " + prefix;
        write(batteries_.frame(prefix));
        expectedDesktop_ = "GL1 DESKACK " + prefix;
        write(desktop_.frame(prefix));
        sendMusic();
        emit changed();
    } else if (fresh() && line.startsWith("GL1 KEY " + tag_ + ' ')) {
        const auto key = MediaKey::parse(line, tag_);
        if (!key) return;
        if (key->request <= lastKey_) {
            if (results_.contains(key->request)) write(results_.value(key->request));
            return;
        }
        lastKey_ = key->request;
        control(key->verb, key->request, key->value);
    } else if (fresh() && line.startsWith("GL1 DONE " + tag_ + ' ')) {
        const auto request = line.split(' ').value(3).toInt();
        if (!results_.contains(request) || line.mid(9) != results_.value(request).trimmed().mid(11)) return;
        results_.remove(request);
        ++controlConfirmed_;
        emit changed();
    }
}

void UsbMonitor::result(int request, const QString &status)
{
    const auto reply = "GL1 RESULT " + tag_ + ' ' + QByteArray::number(request) +
                       ' ' + status.toLatin1() + '\n';
    results_.insert(request, reply);
    while (results_.size() > 16) results_.erase(results_.begin());
    write(reply);
}

void UsbMonitor::control(QString verb, int request, int value)
{
    if (request && !fresh()) return;
    if (controlling_) {
        if (verb == "SEEK" && seeking_ && tag_ == commandTag_) {
            if (queuedSeek_ >= 0 && queuedSeekId_) result(queuedSeekId_, "BUSY");
            queuedSeek_ = value;
            queuedSeekId_ = request;
        } else if (request) result(request, "BUSY");
        return;
    }
    commandTag_ = tag_;
    commandId_ = request;
    controlling_ = true;
    desktopCommand_ = DesktopControls::supports(verb);
    audioCommand_ = desktopCommand_ || verb == "VOL" || verb == "MUTE";
    seeking_ = verb == "SEEK";
    if (desktopCommand_) {
        command_.setFuture(QtConcurrent::run(desktop_.command(verb, value, request != 0)));
        emit changed();
        return;
    }
    if (!audioCommand_) {
        discardCapture_ = processing_;
        nextLine_.stop();
        expectedMusic_.clear();
        expectedNeed_.clear();
        expectedJpeg_.clear();
    }
    feedback_.clear();
    const bool audio = audioCommand_;
    const auto target = hasPlayer() ? current_.media : NowPlaying{};
    command_.setFuture(QtConcurrent::run([this, verb, audio, value, target] {
        return audio ? SystemAudio::execute(verb, value) : smtc_.execute(target, verb, value);
    }));
    emit changed();
}

void UsbMonitor::reset(const QString &status)
{
    queuedSeek_ = -1;
    discardCapture_ = processing_;
    mediaChange_.stop();
    nextLine_.stop();
    tag_.clear();
    identified_ = ready_ = false;
    if (serial_.isOpen()) serial_.close();
    if (ssh_.state() != QProcess::NotRunning) {
        ssh_.closeWriteChannel();
        if (!ssh_.waitForFinished(500)) ssh_.kill();
    }
    input_.clear();
    expected_.clear();
    expectedMusic_.clear();
    expectedSystem_.clear();
    resetInk();
    expectedDesktop_.clear();
    desktopConfirmed_ = 0;
    desktop_.resetLink();
    inkBytes_ = inkConfirmed_ = 0;
    lastPulse_.invalidate();
    lastAudioPulse_.invalidate();
    audioPulses_ = lyricPulses_ = 0;
    expectedBattery_.clear();
    batteryConfirmed_ = 0;
    expectedNeed_.clear();
    expectedJpeg_.clear();
    expectedArt_.clear();
    coversConfirmed_ = pendingSequence_ = 0;
    lastLyric_.clear();
    pendingLyric_.clear();
    lyricBytes_ = lyricCheck_ = lyricChanges_ = 0;
    systemConfirmed_ = 0;
    results_.clear();
    feedback_.clear();
    controlResult_.clear();
    lastKey_ = controlConfirmed_ = confirmed_ = sequence_ = latency_ = musicFrames_ = frameBytes_ = 0;
    current_ = pending_ = {};
    cpu_.clear();
    memory_.clear();
    stamp_.clear();
    status_ = status;
    musicStatus_ = running() ? tr("等待连接") : tr("已停止同步");
    emit changed();
}

void UsbMonitor::stop()
{
    timer_.stop();
    reset(tr("已停止自动连接"));
}

}
