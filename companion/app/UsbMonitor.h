#pragma once

#include "adapters/windows/Usage.h"
#include "DesktopControls.h"
#include "adapters/windows/Smtc.h"
#include "adapters/windows/Lyrics.h"
#include "adapters/windows/QqLyrics.h"
#include "adapters/windows/LyricOutput.h"
#include "adapters/windows/MonitorFeed.h"
#include "adapters/windows/SystemAudio.h"
#include "adapters/windows/PeripheralBattery.h"
#include "adapters/windows/MusicPulse.h"
#include "adapters/windows/InkMask.h"
#include <QMap>
#include <QFutureWatcher>
#include <QFileSystemWatcher>
#include <QElapsedTimer>
#include <QProcess>
#include <QSerialPort>
#include <QTimer>
#include <QVariantList>

namespace glance {

struct MediaSample {
    NowPlaying media;
    LyricLine line;
    LyricTimeline localLines;
    void selectLocalLine(int elapsedMs);
    int nextDelay() const;
    void compensateAck(int elapsedMs);
    void prepareLyric();
    QByteArray syncFrame(const QByteArray &prefix) const;
};

class UsbMonitor final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString status MEMBER status_ NOTIFY changed)
    Q_PROPERTY(QString sampledAt MEMBER stamp_ NOTIFY changed)
    Q_PROPERTY(bool fresh READ fresh NOTIFY changed)
    Q_PROPERTY(bool sampling READ running NOTIFY changed)
    Q_PROPERTY(bool authorized READ fresh NOTIFY changed)
    Q_PROPERTY(bool sharing READ fresh NOTIFY changed)
    Q_PROPERTY(bool trusted READ bound NOTIFY changed)
    Q_PROPERTY(QString connectionText READ connectionText NOTIFY changed)
    Q_PROPERTY(QString connectionHint MEMBER status_ NOTIFY changed)
    Q_PROPERTY(QVariantList cpuHistory MEMBER cpu_ NOTIFY changed)
    Q_PROPERTY(QVariantList memoryHistory MEMBER memory_ NOTIFY changed)
    Q_PROPERTY(int confirmed MEMBER confirmed_ NOTIFY changed)
    Q_PROPERTY(int latency MEMBER latency_ NOTIFY changed)
    Q_PROPERTY(QString host READ host NOTIFY changed)
    Q_PROPERTY(QString music READ music NOTIFY changed)
    Q_PROPERTY(QString musicStatus MEMBER musicStatus_ NOTIFY changed)
    Q_PROPERTY(QString trackTitle READ trackTitle NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QString album READ album NOTIFY changed)
    Q_PROPERTY(QString coverUrl READ coverUrl NOTIFY changed)
    Q_PROPERTY(QString musicBase READ musicBase NOTIFY changed)
    Q_PROPERTY(QString musicAccent READ musicAccent NOTIFY changed)
    Q_PROPERTY(QString playerName READ playerName NOTIFY changed)
    Q_PROPERTY(bool systemMedia READ systemMedia NOTIFY changed)
    Q_PROPERTY(bool hasCover READ hasCover NOTIFY changed)
    Q_PROPERTY(bool canPrevious READ canPrevious NOTIFY changed)
    Q_PROPERTY(bool canToggle READ canToggle NOTIFY changed)
    Q_PROPERTY(bool canNext READ canNext NOTIFY changed)
    Q_PROPERTY(int coversConfirmed MEMBER coversConfirmed_ NOTIFY changed)
    Q_PROPERTY(QString lyric READ lyric NOTIFY changed)
    Q_PROPERTY(QString previousLyric READ previousLyric NOTIFY changed)
    Q_PROPERTY(QString nextLyric READ nextLyric NOTIFY changed)
    Q_PROPERTY(int positionMs READ positionMs NOTIFY changed)
    Q_PROPERTY(int lyricStartMs READ lyricStartMs NOTIFY changed)
    Q_PROPERTY(int lyricEndMs READ lyricEndMs NOTIFY changed)
    Q_PROPERTY(QVariantList lyricOffsets READ lyricOffsets NOTIFY changed)
    Q_PROPERTY(QString lyricSource READ lyricSource NOTIFY changed)
    Q_PROPERTY(QString lyricsFolder MEMBER lyricsFolder_ NOTIFY changed)
    Q_PROPERTY(QString lyricFile READ lyricFile NOTIFY changed)
    Q_PROPERTY(bool monitorEnabled READ monitorEnabled WRITE setMonitorEnabled NOTIFY changed)
    Q_PROPERTY(bool monitorConnected READ monitorConnected NOTIFY changed)
    Q_PROPERTY(bool onlineLyrics READ onlineLyrics WRITE setOnlineLyrics NOTIFY changed)
    Q_PROPERTY(QString lyricStatus READ lyricStatus NOTIFY changed)
    Q_PROPERTY(bool lyricWritten MEMBER lyricWritten_ NOTIFY changed)
    Q_PROPERTY(QString lyricOutput READ lyricOutput CONSTANT)
    Q_PROPERTY(bool preferQQ READ preferQQ WRITE setPreferQQ NOTIFY changed)
    Q_PROPERTY(bool launchAtLogin READ launchAtLogin WRITE setLaunchAtLogin NOTIFY startupChanged)
    Q_PROPERTY(QString startupError MEMBER startupError_ NOTIFY startupChanged)
    Q_PROPERTY(bool directUsb READ directUsb CONSTANT)
    Q_PROPERTY(bool hasPlayer READ hasPlayer NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool seekBusy READ seekBusy NOTIFY changed)
    Q_PROPERTY(int position READ position NOTIFY changed)
    Q_PROPERTY(int duration READ duration NOTIFY changed)
    Q_PROPERTY(bool canSeek READ canSeek NOTIFY changed)
    Q_PROPERTY(int volume READ volume NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(int systemConfirmed MEMBER systemConfirmed_ NOTIFY changed)
    Q_PROPERTY(glance::DesktopControls *desktop READ desktop CONSTANT)
    Q_PROPERTY(int desktopConfirmed MEMBER desktopConfirmed_ NOTIFY changed)
    Q_PROPERTY(int mouseBattery READ mouseBattery NOTIFY batteriesChanged)
    Q_PROPERTY(int keyboardBattery READ keyboardBattery NOTIFY batteriesChanged)
    Q_PROPERTY(QString mouseBatteryName READ mouseBatteryName NOTIFY batteriesChanged)
    Q_PROPERTY(QString keyboardBatteryName READ keyboardBatteryName NOTIFY batteriesChanged)
    Q_PROPERTY(int batteryConfirmed MEMBER batteryConfirmed_ NOTIFY changed)
    Q_PROPERTY(bool readingBatteries READ readingBatteries NOTIFY batteriesChanged)
    Q_PROPERTY(int musicFrames MEMBER musicFrames_ NOTIFY changed)
    Q_PROPERTY(int inkConfirmed MEMBER inkConfirmed_ NOTIFY changed)
    Q_PROPERTY(int inkBytes MEMBER inkBytes_ NOTIFY changed)
    Q_PROPERTY(int audioPulses MEMBER audioPulses_ NOTIFY changed)
    Q_PROPERTY(int lyricPulses MEMBER lyricPulses_ NOTIFY changed)
    Q_PROPERTY(int frameBytes MEMBER frameBytes_ NOTIFY changed)
    Q_PROPERTY(QString mediaFeedback MEMBER feedback_ NOTIFY changed)
    Q_PROPERTY(QString controlResult MEMBER controlResult_ NOTIFY changed)
    Q_PROPERTY(int controlConfirmed MEMBER controlConfirmed_ NOTIFY changed)
public:
    explicit UsbMonitor(QString host);
    ~UsbMonitor() override;
    QString host() const;
    DesktopControls *desktop() { return &desktop_; }
    const DesktopControls *desktop() const { return &desktop_; }
    QString connectionText() const;
    bool running() const { return timer_.isActive(); }
    bool bound() const { return !host_.isEmpty() || !binding_.isEmpty(); }
    bool fresh() const { return running() && ready_ && confirmed_ && lastAck_.elapsed() <= 5000; }
    bool hasPlayer() const { return !trackTitle().isEmpty() && lastMusic_.isValid() && lastMusic_.elapsed() <= 5000; }
    bool playing() const { return hasPlayer() && current_.media.playing; }
    bool busy() const { return controlling_; }
    bool seekBusy() const { return controlling_ && seeking_; }
    QString music() const { return hasPlayer() ? trackTitle() + "  ·  " + artist() : tr("等待媒体播放"); }
    QString trackTitle() const { return current_.media.title; }
    QString artist() const { return current_.media.artist; }
    QString album() const { return current_.media.album; }
    QString coverUrl() const { return current_.media.art.url; }
    QString musicBase() const { return QString::fromLatin1('#' + current_.media.art.base); }
    QString musicAccent() const { return QString::fromLatin1('#' + current_.media.art.accent); }
    bool systemMedia() const { return !current_.media.session.isEmpty(); }
    bool hasCover() const { return !current_.media.art.pixels.isEmpty(); }
    QString playerName() const { return current_.media.qq() ? tr("QQ 音乐") : tr("Windows 媒体"); }
    QString lyric() const { return current_.line.text; }
    QString previousLyric() const { return current_.line.previous; }
    QString nextLyric() const { return current_.line.next; }
    int positionMs() const { return current_.media.positionMs; }
    int lyricStartMs() const { return current_.line.startMs; }
    int lyricEndMs() const { return current_.line.endMs; }
    QVariantList lyricOffsets() const;
    QString lyricSource() const { return current_.line.source; }
    QString lyricFile() const { return liveFile_.path(); }
    bool monitorEnabled() const { return monitorEnabled_; }
    bool monitorConnected() const { return feed_.connected(); }
    int lyricBytes() const { return lyricBytes_; }
    int lyricCheck() const { return lyricCheck_; }
    int lyricChanges() const { return lyricChanges_; }
    int position() const { return current_.media.position; }
    int duration() const { return current_.media.duration; }
    bool canSeek() const { return hasPlayer() && (current_.media.flags & NowPlaying::Seek); }
    bool canPrevious() const { return hasPlayer() && (current_.media.flags & NowPlaying::Previous); }
    bool canToggle() const { return hasPlayer() && (current_.media.flags & NowPlaying::Toggle); }
    bool canNext() const { return hasPlayer() && (current_.media.flags & NowPlaying::Next); }
    int volume() const { return audio_.volume; }
    bool muted() const { return audio_.muted; }
    int mouseBattery() const { return batteries_.mouse.percent; }
    int keyboardBattery() const { return batteries_.keyboard.percent; }
    QString mouseBatteryName() const { return batteries_.mouse.name; }
    QString keyboardBatteryName() const { return batteries_.keyboard.name; }
    bool readingBatteries() const { return readingBatteries_; }
    Q_INVOKABLE void refreshBatteries();
    bool onlineLyrics() const { return onlineLyrics_; }
    QString lyricStatus() const { return online_.status(); }
    QString lyricOutput() const { return output_.path(); }
    bool preferQQ() const { return preferQQ_; }
    bool directUsb() const { return host_.isEmpty(); }
    bool launchAtLogin() const;
    void setLaunchAtLogin(bool enabled);
    Q_INVOKABLE void forgetDevice();
    void setOnlineLyrics(bool enabled);
    void setPreferQQ(bool enabled);
    Q_INVOKABLE void chooseLyricsFolder();
    Q_INVOKABLE void chooseLyricFile();
    Q_INVOKABLE void clearLyricFile();
    void setMonitorEnabled(bool enabled);
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void reconnect() { stop(); start(); }
    Q_INVOKABLE void previous() { control("PREV"); }
    Q_INVOKABLE void togglePlayback() { control("TOGGLE"); }
    Q_INVOKABLE void next() { control("NEXT"); }
    Q_INVOKABLE void stopPlayback() { control("STOP"); }
    Q_INVOKABLE void setVolume(int percent) { control("VOL", 0, percent); }
    Q_INVOKABLE void setMuted(bool muted) { control("MUTE", 0, int(muted)); }
    Q_INVOKABLE void seek(int seconds) { if (canSeek()) control("SEEK", 0, seconds); }
    Q_INVOKABLE void hideToTray() { emit trayRequested(); }
signals:
    void batteriesChanged();
    void musicPulse(int strength);
    void changed();
    void startupChanged();
    void trayRequested();
private:
    void tick();
    void refreshMedia();
    void openLink();
    void receive();
    void handle(const QByteArray &line);
    void write(const QByteArray &frame);
    void sendMusic();
    void musicReady();
    void sendInk();
    void inkReady();
    void resetInk();
    void sendPulse(int strength, bool fromAudio);
    LyricLine externalLine(const NowPlaying &media);
    void setLyricFile(const QString &path);
    void scheduleLyrics();
    void control(QString verb, int request = 0, int value = -1);
    void result(int request, const QString &status);
    void refreshAudio();
    void reset(const QString &status);
    QString host_, binding_, candidate_, status_, stamp_, lyricsFolder_;
    QString startupError_;
    bool launchAtLogin_ = false;
    QProcess ssh_;
    QSerialPort serial_;
    QTimer timer_;
    QTimer localTimer_;
    QTimer lyricTimer_;
    QTimer nextLine_;
    QTimer mediaChange_;
    QqLyrics online_;
    LyricOutput output_;
    QFileSystemWatcher lyricWatcher_;
    CurrentLyricFile liveFile_;
    MonitorFeed feed_;
    quint16 monitorPort_ = 3000;
    bool monitorEnabled_ = false;
    int lyricBytes_ = 0, lyricCheck_ = 0, lyricChanges_ = 0;
    QByteArray lastLyric_, pendingLyric_;
    AudioState audio_;
    QFutureWatcher<AudioState> audioRead_;
    QElapsedTimer audioAt_;
    PeripheralBattery batteries_;
    QFutureWatcher<PeripheralBattery> batteryRead_;
    QTimer batteryTimer_;
    QElapsedTimer batteryAt_;
    QByteArray expectedBattery_;
    int batteryConfirmed_ = 0;
    bool readingBatteries_ = false;
    Usage usage_;
    QVariantList cpu_, memory_;
    QElapsedTimer lastAck_, lastMusic_, sentAt_;
    Smtc smtc_;
    MusicPulse pulse_;
    QTimer cueTimer_;
    QElapsedTimer lastPulse_, lastAudioPulse_;
    int audioPulses_ = 0, lyricPulses_ = 0;
    QByteArray expectedNeed_, expectedJpeg_, expectedArt_;
    QFutureWatcher<InkMask> inkRender_;
    QString inkFamily_;
    QByteArray inkPrefix_, inkJob_, inkExpected_, inkText_;
    int inkFlags_ = 0, inkConfirmed_ = 0, inkBytes_ = 0;
    char inkRole_ = 0;
    bool inkRendering_ = false, inkRequested_ = false;
    int coversConfirmed_ = 0, pendingSequence_ = 0;
    QByteArray tag_, expected_, expectedMusic_, expectedSystem_, input_;
    QString musicStatus_, feedback_, controlResult_;
    int musicFrames_ = 0, frameBytes_ = 0, pendingSize_ = 0;
    bool identified_ = false, ready_ = false;
    bool onlineLyrics_ = true, lyricWritten_ = true;
    bool preferQQ_ = true;
    bool controlling_ = false, processing_ = false;
    MediaSample current_, pending_;
    QFutureWatcher<MediaSample> capture_;
    QFutureWatcher<QString> command_;
    QByteArray captureTag_, commandTag_;
    QMap<int, QByteArray> results_;
    int systemConfirmed_ = 0;
    DesktopControls desktop_;
    QByteArray expectedDesktop_;
    int desktopConfirmed_ = 0;
    bool desktopCommand_ = false;
    bool audioCommand_ = false, seeking_ = false, discardCapture_ = false;
    int queuedSeek_ = -1, queuedSeekId_ = 0;
    int captureSequence_ = 0, commandId_ = 0, lastKey_ = 0, controlConfirmed_ = 0;
    int sequence_ = 0, confirmed_ = 0, latency_ = 0;
};

}
