#pragma once

#include "adapters/windows/DesktopAudio.h"
#include "adapters/windows/DesktopSensors.h"
#include "adapters/windows/DisplayBrightness.h"
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QTimer>
#include <functional>

namespace glance {

struct DesktopSnapshot {
    SensorState sensors;
    DesktopAudioState audio;
    DisplayState display;
    int scenes = 0;
    QByteArray frame(const QByteArray &prefix) const;
};

class DesktopControls final : public QObject {
    Q_OBJECT
    Q_PROPERTY(qint64 down READ down NOTIFY changed)
    Q_PROPERTY(qint64 up READ up NOTIFY changed)
    Q_PROPERTY(int gpu READ gpu NOTIFY changed)
    Q_PROPERTY(int fan READ fan NOTIFY changed)
    Q_PROPERTY(int music READ music NOTIFY changed)
    Q_PROPERTY(int browser READ browser NOTIFY changed)
    Q_PROPERTY(int game READ game NOTIFY changed)
    Q_PROPERTY(int brightness READ brightness NOTIFY changed)
    Q_PROPERTY(QString displayName READ displayName NOTIFY changed)
    Q_PROPERTY(QStringList outputs READ outputs NOTIFY outputsChanged)
    Q_PROPERTY(int output READ output NOTIFY outputsChanged)
    Q_PROPERTY(QStringList scenes READ scenes NOTIFY changed)
    Q_PROPERTY(QString games READ games NOTIFY changed)
    Q_PROPERTY(QString feedback MEMBER feedback_ NOTIFY changed)
public:
    DesktopControls();
    ~DesktopControls() override;
    qint64 down() const { return state_.sensors.down; }
    qint64 up() const { return state_.sensors.up; }
    int gpu() const { return state_.sensors.gpu; }
    int fan() const { return state_.sensors.fan; }
    int music() const { return state_.audio.music; }
    int browser() const { return state_.audio.browser; }
    int game() const { return state_.audio.game; }
    int brightness() const { return state_.display.brightness; }
    QString displayName() const { return state_.display.name; }
    QStringList outputs() const { return state_.audio.outputs; }
    int output() const { return state_.audio.output; }
    QStringList scenes() const;
    QString games() const { return games_.join(QStringLiteral("、")); }
    Q_INVOKABLE void chooseScene(int index);
    Q_INVOKABLE void clearScene(int index);
    Q_INVOKABLE void chooseGames();
    Q_INVOKABLE void clearGames();
    Q_INVOKABLE void execute(const QString &verb, int value);
    static bool supports(const QString &verb);
    std::function<QString()> command(const QString &verb, int value, bool fromBoard);
    void finished(const QString &result);
    QByteArray frame(const QByteArray &prefix);
    void acknowledge();
    void resetLink();
signals:
    void changed();
    void outputsChanged();
    void requested(QString verb, int value);
private:
    void sample();
    void refreshAudio();
    void refreshDisplay();
    void saveConfig();
    DesktopSnapshot state_, sent_, confirmed_;
    QElapsedTimer confirmedAt_, audioAt_, sensorAt_, displayAt_;
    DesktopSensors sensors_;
    QFutureWatcher<SensorState> sensorRead_;
    QFutureWatcher<DesktopAudioState> audioRead_;
    QFutureWatcher<DisplayState> displayRead_;
    QTimer timer_;
    QStringList scenes_[2], games_;
    QString feedback_, active_;
    bool displayRefreshQueued_ = false;
    quint64 config_ = 0, sentConfig_ = 0, confirmedConfig_ = 0;
};

}
