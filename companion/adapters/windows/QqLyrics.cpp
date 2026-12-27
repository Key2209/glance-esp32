#include "QqLyrics.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QUrlQuery>

namespace glance {
namespace {

constexpr int limit = 1024 * 1024;

QString normalized(QString value)
{
    return value.normalized(QString::NormalizationForm_KC).simplified().toCaseFolded();
}

QString unescape(QString text)
{
    return text.replace("&apos;", "'").replace("&#39;", "'").replace("&quot;", "\"")
        .replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&");
}

bool identifier(const QString &mid)
{
    static const QRegularExpression format(QStringLiteral("^[A-Za-z0-9]{8,32}$"));
    return format.match(mid).hasMatch();
}

bool sameDuet(const LyricIdentity &wanted, const LyricIdentity &song)
{
    if (wanted.title != song.title || wanted.singers.size() < 2 ||
        wanted.singers.size() != song.singers.size()) return false;
    auto missing = wanted.singers;
    auto extra = song.singers;
    for (const auto &name : wanted.singers)
        if (extra.removeOne(name)) missing.removeOne(name);
    if (missing.size() != 1) return false;
    static const QRegularExpression alias(QStringLiteral(
        R"(^(?!dj|mc|mix|remix|live|cover)[a-z]{3,16} ?(\p{Han}{3,5})$)"));
    const auto longer = missing.first().size() > extra.first().size() ? missing.first() : extra.first();
    const auto shorter = longer == missing.first() ? extra.first() : missing.first();
    const auto match = alias.match(longer);
    return match.hasMatch() && match.captured(1) == shorter;
}

}

QqLyrics::~QqLyrics()
{
    reset();
}

void QqLyrics::reset()
{
    if (reply_) {
        reply_->disconnect(this);
        reply_->abort();
        reply_->deleteLater();
        reply_ = nullptr;
    }
    lines_.clear();
    title_.clear();
    artist_.clear();
    album_.clear();
    status_.clear();
    failed_.invalidate();
    retryMs_ = 0;
    duration_ = 0;
    cacheKey_.clear();
    queries_.clear();
    pending_.clear();
    tried_.clear();
    singerMid_.clear();
    catalogTried_ = false;
    albumOffset_ = 0;
    transient_ = false;
}

QStringList QqLyrics::matches(const QJsonArray &items, const QString &title, const QString &artist,
                              const QString &album, int duration)
{
    const auto wanted = LyricIdentity::from(title, artist);
    if (wanted.title.isEmpty() || wanted.singers.isEmpty()) return {};
    const auto record = normalized(album);
    QStringList sameAlbum;
    QStringList exact, alternatives, aliases;
    for (const auto &entry : items) {
        const auto song = entry.toObject();
        const auto mid = song["mid"].toString();
        const auto name = unescape(song["name"].toString());
        const auto singer = unescape(song["singer"].toString());
        if (!identifier(mid) || name.size() > 512 || singer.size() > 512) continue;
        const auto seconds = song["interval"].toVariant().toInt();
        if (duration > 0 && seconds > 0 && qAbs(duration - seconds) > 2) continue;
        const auto candidate = LyricIdentity::from(name, singer);
        if (!(candidate == wanted)) {
            if (sameDuet(wanted, candidate)) aliases.append(mid);
            continue;
        }
        auto albumName = song["album"].toString();
        if (albumName.isEmpty()) albumName = song["album"].toObject()["name"].toString();
        if (albumName.isEmpty()) albumName = song["albumname"].toString();
        if (!record.isEmpty() && normalized(unescape(albumName)) == record)
            sameAlbum.append(mid);
        else if (normalized(name) == normalized(title) && normalized(singer) == normalized(artist))
            exact.append(mid);
        else alternatives.append(mid);
    }
    exact = sameAlbum + exact;
    exact.append(alternatives);
    exact.append(aliases);
    exact.removeDuplicates();
    return exact;
}

QStringList QqLyrics::albumTracks(const QJsonArray &items, const QString &title, const QString &artist,
                                  const QString &album, int duration)
{
    if (album.trimmed().isEmpty() || duration <= 0) return {};
    QJsonArray qualified;
    for (const auto &item : items) {
        const auto song = item.toObject()["songInfo"].toObject();
        const auto record = song["album"].toObject()["name"].toString();
        const int seconds = song["interval"].toInt();
        if (normalized(record) != normalized(album) || seconds <= 0 || qAbs(duration - seconds) > 2) continue;
        QStringList credits;
        for (const auto &entry : song["singer"].toArray()) credits.append(entry.toObject()["name"].toString());
        qualified.append(QJsonObject{{"name", song["title"]}, {"singer", credits.join('/')}, {"mid", song["mid"]}});
    }
    return matches(qualified, title, artist);
}

LyricTimeline QqLyrics::decode(const QString &value, int duration)
{
    if (value.isEmpty() || value.size() > limit) return {};
    auto raw = value.trimmed();
    if (raw.startsWith(QChar(0xfeff))) raw.remove(0, 1);
    auto text = raw.startsWith('[') ? raw :
        QString::fromUtf8(QByteArray::fromBase64(raw.remove('\r').remove('\n').toLatin1(),
                                                 QByteArray::AbortOnBase64DecodingErrors));
    auto lines = Lyrics::timeline(unescape(text));
    while (!lines.isEmpty() && duration > 0 && lines.lastKey() > (qint64(duration) + 5) * 1000 &&
           lines.last().text.isEmpty()) lines.erase(std::prev(lines.end()));
    if (lines.isEmpty() || lines.size() > 8192 ||
        (duration > 0 && lines.lastKey() > (qint64(duration) + 5) * 1000)) return {};
    return lines;
}

LyricLine QqLyrics::current(const QString &title, const QString &artist, const QString &album,
                            int positionMs, int duration)
{
    if (title != title_ || artist != artist_ || (!album.isEmpty() && !album_.isEmpty() && album != album_) ||
        (duration_ > 0 && duration > 0 && qAbs(duration_ - duration) > 2)) {
        reset();
        title_ = title;
        artist_ = artist;
        album_ = album;
    }
    if (!album.isEmpty()) album_ = album;
    if (duration > 0) duration_ = duration;
    if (title_.trimmed().isEmpty() || artist_.trimmed().isEmpty() || title_.size() > 256 ||
        artist_.size() > 256 || duration <= 0 || duration > 65535 || positionMs < 0) return {};
    if (cacheKey_.isEmpty()) {
        cacheKey_ = QStringList{normalized(title_), normalized(artist_), normalized(album_),
                                QString::number(duration_)}.join(QChar::Null);
        if (const auto *hit = cache_.object(cacheKey_)) lines_ = *hit;
    }
    if (lines_.isEmpty() && !reply_ && (!failed_.isValid() || failed_.elapsed() >= retryMs_)) {
        const auto wanted = LyricIdentity::from(title_, artist_);
        if (wanted.title.isEmpty() || wanted.singers.isEmpty()) return {};
        queries_ = QStringList{normalized(title_ + ' ' + artist_),
                               wanted.title + ' ' + wanted.singers.first(), wanted.title};
        queries_.removeDuplicates();
        pending_.clear();
        tried_.clear();
        catalogTried_ = false;
        albumOffset_ = 0;
        transient_ = false;
        advance();
    }
    return Lyrics::at(lines_, positionMs, QStringLiteral("QQ 音乐 · 在线 LRC"), duration * 1000);
}

void QqLyrics::advance()
{
    if (tried_.size() < 4) {
        if (!pending_.isEmpty()) {
            tried_.append(pending_.takeFirst());
            return request(Request::Lyric, tried_.last());
        }
        if (!queries_.isEmpty()) return request(Request::Search, queries_.takeFirst());
    }
    if (!catalogTried_ && !album_.trimmed().isEmpty() && album_.size() <= 256) {
        catalogTried_ = true;
        return request(Request::Singer, LyricIdentity::from(title_, artist_).singers.first());
    }
    retry(!transient_);
}

void QqLyrics::request(Request kind, const QString &key)
{
    kind_ = kind;
    const bool post = kind != Request::Search && kind != Request::Singer;
    status_ = tr("正在匹配歌词");
    QUrl url(post ? QStringLiteral("https://u.y.qq.com/cgi-bin/musicu.fcg")
                       : QStringLiteral("https://c.y.qq.com/splcloud/fcgi-bin/smartbox_new.fcg"));
    QByteArray payload;
    if (post) {
        QJsonObject method;
        if (kind == Request::Albums) {
            method = {{"module", "music.musichallAlbum.AlbumListServer"}, {"method", "GetAlbumList"},
                      {"param", QJsonObject{{"singerMid", key}, {"order", 1}, {"num", 80}, {"begin", albumOffset_}}}};
        } else if (kind == Request::Tracks) {
            method = {{"module", "music.musichallAlbum.AlbumSongList"}, {"method", "GetAlbumSongList"},
                      {"param", QJsonObject{{"albumMid", key}, {"order", 2}, {"num", 100}, {"begin", 0}}}};
        } else {
            const QJsonObject parameters{{"songMID", key}, {"songID", 0}, {"qrc", 0}, {"trans", 0}, {"roma", 0}};
            method = {{"module", "music.musichallSong.PlayLyricInfo"},
                      {"method", "GetPlayLyricInfo"}, {"param", parameters}};
        }
        const QJsonObject common{{"ct", 24}, {"format", "json"}, {"inCharset", "utf-8"},
                                 {"outCharset", "utf-8"}, {"platform", "yqq.json"}, {"uin", 0}};
        payload = QJsonDocument(QJsonObject{{"comm", common}, {"req_1", method}}).toJson(QJsonDocument::Compact);
    } else {
        QUrlQuery query;
        query.addQueryItem("format", "json");
        query.addQueryItem("key", QString::fromLatin1(QUrl::toPercentEncoding(key)));
        url.setQuery(query);
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setRawHeader("Accept", "application/json");
    if (post) request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    reply_ = post ? network_.post(request, payload) : network_.get(request);
    reply_->setReadBufferSize(limit + 1);
    connect(reply_, &QNetworkReply::readyRead, this, [this] {
        if (reply_->bytesAvailable() > limit) reply_->abort();
    });
    connect(reply_, &QNetworkReply::finished, this, &QqLyrics::finish);
    QTimer::singleShot(6000, reply_, &QNetworkReply::abort);
}

void QqLyrics::retry(bool unavailable)
{
    failed_.start();
    retryMs_ = unavailable ? qBound(15000, retryMs_ * 2, 90000) : qBound(3000, retryMs_ * 2, 30000);
    status_ = unavailable ? tr("未匹配到这首歌的同步歌词") : tr("歌词服务暂时不可用，稍后自动重试");
    emit changed();
}

void QqLyrics::finish()
{
    auto *response = reply_;
    reply_ = nullptr;
    response->deleteLater();
    if (qEnvironmentVariableIsSet("GLANCE_LYRICS_TRACE"))
        qInfo() << "QQ lyrics" << int(kind_) << response->error()
                << response->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()
                << response->bytesAvailable();
    if (response->error() != QNetworkReply::NoError ||
        response->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200 ||
        response->bytesAvailable() > limit) return retry(false);
    const auto result = QJsonDocument::fromJson(response->read(limit + 1)).object();
    if (result.value("code").toInt(-1) != 0) return retry(false);
    if (kind_ == Request::Singer) {
        const auto items = result["data"].toObject()["singer"].toObject()["itemlist"].toArray();
        const auto singer = LyricIdentity::from(title_, artist_).singers.first();
        for (const auto &item : items) {
            const auto entry = item.toObject();
            if (normalized(entry["name"].toString()) != singer || !identifier(entry["mid"].toString())) continue;
            singerMid_ = entry["mid"].toString();
            return request(Request::Albums, singerMid_);
        }
        return retry(true);
    }
    if (kind_ == Request::Search) {
        const auto items = result["data"].toObject()["song"].toObject()["itemlist"].toArray();
        for (const auto &mid : matches(items, title_, artist_, album_, duration_))
            if (!tried_.contains(mid)) pending_.append(mid);
        return advance();
    }
    const auto call = result["req_1"].toObject();
    if (call.value("code").toInt(-1) != 0) {
        transient_ = true;
        return advance();
    }
    const auto data = call["data"].toObject();
    if (kind_ == Request::Albums) {
        const auto albums = data["albumList"].toArray();
        for (const auto &item : albums) {
            const auto entry = item.toObject();
            const auto mid = entry["albumMid"].toString();
            if (identifier(mid) && normalized(entry["albumName"].toString()) == normalized(album_))
                return request(Request::Tracks, mid);
        }
        albumOffset_ += albums.size();
        if (!albums.isEmpty() && albumOffset_ < data["total"].toInt() && albumOffset_ < 320 && albums.size() >= 80)
            return request(Request::Albums, singerMid_);
        return retry(true);
    }
    if (kind_ == Request::Tracks) {
        const auto candidates = albumTracks(data["songList"].toArray(), title_, artist_, album_, duration_);
        for (const auto &mid : candidates) {
            if (tried_.contains(mid)) continue;
            tried_.append(mid);
            return request(Request::Lyric, mid);
        }
        return retry(true);
    }
    lines_ = decode(data["lyric"].toString(), duration_);
    if (lines_.isEmpty()) return advance();
    cache_.insert(cacheKey_, new LyricTimeline(lines_), qMax(512, int(lines_.size())));
    status_.clear();
    emit changed();
}

}
