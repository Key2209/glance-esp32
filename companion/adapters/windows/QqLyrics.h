#pragma once

#include "Lyrics.h"
#include <QCache>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QNetworkAccessManager>

namespace glance {

class QqLyrics final : public QObject {
    Q_OBJECT
public:
    ~QqLyrics() override;
    LyricLine current(const QString &title, const QString &artist, const QString &album,
                      int positionMs, int duration);
    void reset();
    QString status() const { return status_; }
    static QStringList matches(const QJsonArray &items, const QString &title, const QString &artist,
                               const QString &album = {}, int duration = 0);
    static QStringList albumTracks(const QJsonArray &items, const QString &title, const QString &artist,
                                   const QString &album, int duration);
    static QString match(const QJsonArray &items, const QString &title, const QString &artist)
    {
        return matches(items, title, artist).value(0);
    }
    static LyricTimeline decode(const QString &value, int duration);
signals:
    void changed();
private:
    void advance();
    enum class Request { Search, Lyric, Singer, Albums, Tracks };
    void request(Request kind, const QString &key);
    void finish();
    void retry(bool unavailable);
    QNetworkAccessManager network_;
    QNetworkReply *reply_ = nullptr;
    LyricTimeline lines_;
    QCache<QString, LyricTimeline> cache_{8192};
    QElapsedTimer failed_;
    QString title_, artist_, album_, status_, cacheKey_;
    QStringList queries_, pending_, tried_;
    QString singerMid_;
    int duration_ = 0, retryMs_ = 0;
    int albumOffset_ = 0;
    Request kind_ = Request::Search;
    bool catalogTried_ = false, transient_ = false;
};

}
