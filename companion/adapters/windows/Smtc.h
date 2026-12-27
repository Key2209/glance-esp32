#pragma once

#include "QqMusic.h"
#include <atomic>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QMutex>
#include <QProcess>
#include <QThread>

namespace glance {

struct Artwork {
    QString key, url;
    QByteArray id = "00000000";
    QByteArray pixels, jpeg;
    QByteArray base = "273b52", accent = "a4e6d6";
    static Artwork decode(const QByteArray &image, const QString &key);
};

struct NowPlaying {
    QString session, app, title, artist, album;
    Artwork art;
    bool playing = false, nativeSeek = false, windowToggle = false;
    int position = 0, positionMs = 0, duration = 0, flags = 0;
    int durationMs = 0;
    double rate = 1.0;
    QElapsedTimer sampledAt;

    enum Capability { Previous = 1, Toggle = 2, Next = 4, Seek = 8 };
    bool qq() const {
        return app.compare(QStringLiteral("QQMusic.exe"), Qt::CaseInsensitive) == 0 ||
               app.compare(QStringLiteral("Tencent.QQMusic"), Qt::CaseInsensitive) == 0;
    }
    bool supports(const QString &verb) const;
    bool canSeekWindow(const QqMusic &window) const;
    bool needsWindowTimeline(qint64 ageMs) const;
    void advance(int elapsedMs, int limitMs = 65535000);
    void reconcileQQ(const QqMusic &window, int elapsedMs);
    static NowPlaying fromSystem(const QJsonObject &data);
};

class Smtc : public QObject {
    Q_OBJECT
public:
    Smtc();
    ~Smtc();
    NowPlaying sample(bool preferQQ = false);
    QString execute(const NowPlaying &target, const QString &verb, int value);
signals:
    void mediaChanged();
private:
    QJsonObject exchange(const QJsonObject &request);
    QThread thread_;
    QMutex mediaLock_;
    QProcess *bridge_;
    QElapsedTimer seekProbe_, retry_;
    QString seekSession_, seekTitle_, seekArtist_;
    std::atomic_bool refreshQQ_{false};
    bool observedPlaying_ = false;
    int seekRetryMs_ = 1500;
    QqMusic lastWindow_;
    Artwork cached_;
};

}
