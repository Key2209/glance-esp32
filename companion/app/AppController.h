#pragma once

#include "core/Session.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

namespace glance {

class AppController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool trusted READ trusted NOTIFY connectionChanged)
    Q_PROPERTY(bool authorized READ authorized NOTIFY connectionChanged)
    Q_PROPERTY(bool pairing READ pairing NOTIFY connectionChanged)
    Q_PROPERTY(bool verifying READ verifying NOTIFY connectionChanged)
    Q_PROPERTY(QString connectionText READ connectionText NOTIFY connectionChanged)
    Q_PROPERTY(QString connectionHint READ connectionHint NOTIFY connectionChanged)
    Q_PROPERTY(int secondsLeft READ secondsLeft NOTIFY countdownChanged)

    Q_PROPERTY(bool sampling READ sampling WRITE setSampling NOTIFY metricsChanged)
    Q_PROPERTY(bool fresh READ fresh NOTIFY metricsChanged)
    Q_PROPERTY(bool sharing READ sharing NOTIFY metricsChanged)
    Q_PROPERTY(QString sampledAt READ sampledAt NOTIFY metricsChanged)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY metricsChanged)
    Q_PROPERTY(QVariantList memoryHistory READ memoryHistory NOTIFY metricsChanged)

    Q_PROPERTY(bool hasPlayer READ hasPlayer NOTIFY playbackChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playbackChanged)
    Q_PROPERTY(QString trackTitle READ trackTitle NOTIFY playbackChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY playbackChanged)
    Q_PROPERTY(QString mediaFeedback READ mediaFeedback NOTIFY playbackChanged)

public:
    explicit AppController(Desktop &desktop);

    bool trusted() const { return session_.trusted(); }
    bool authorized() const { return session_.authorized(); }
    bool pairing() const { return session_.state() == Session::State::AwaitingApproval; }
    bool verifying() const { return session_.state() == Session::State::Verifying; }
    QString connectionText() const;
    QString connectionHint() const;
    int secondsLeft() const { return session_.secondsLeft(Session::Clock::now()); }

    Q_INVOKABLE void requestPairing();
    Q_INVOKABLE void decidePairing(bool allow);
    Q_INVOKABLE void reconnect();
    Q_INVOKABLE void disconnectDevice();
    Q_INVOKABLE void revoke();

    bool sampling() const { return sampleTimer_.isActive(); }
    void setSampling(bool enabled);
    bool fresh() const { return session_.fresh(Session::Clock::now()); }
    bool sharing() const { return sampling() && session_.sharedMetrics(Session::Clock::now()).has_value(); }
    QString sampledAt() const { return sampledAt_; }
    QVariantList cpuHistory() const { return cpuHistory_; }
    QVariantList memoryHistory() const { return memoryHistory_; }

    bool hasPlayer() const { return playback_.has_value(); }
    bool playing() const { return playback_ && playback_->playing; }
    QString trackTitle() const;
    QString artist() const;
    QString mediaFeedback() const { return mediaFeedback_; }
    void refreshPlayback();
    Q_INVOKABLE void previous() { control(MediaCommand::Previous); }
    Q_INVOKABLE void togglePlayback() { control(MediaCommand::TogglePlayback); }
    Q_INVOKABLE void next() { control(MediaCommand::Next); }

signals:
    void connectionChanged();
    void countdownChanged();
    void metricsChanged();
    void playbackChanged();

private:
    void publishConnection();
    void sample();
    void control(MediaCommand command);

    Session session_;
    QTimer countdown_;
    QTimer verification_;
    QTimer sampleTimer_;
    QTimer staleTimer_;
    QVariantList cpuHistory_;
    QVariantList memoryHistory_;
    QString sampledAt_;
    std::optional<Playback> playback_;
    QString mediaFeedback_;
};

}
