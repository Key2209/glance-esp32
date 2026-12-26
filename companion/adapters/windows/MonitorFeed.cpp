#include "MonitorFeed.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <cmath>

namespace glance {
namespace {

constexpr int maximumBytes = 2 * 1024 * 1024;
constexpr int maximumTime = 86400000;

QString normalized(const QString &value)
{
    return value.normalized(QString::NormalizationForm_KC).simplified().toCaseFolded();
}

int milliseconds(const QJsonValue &value)
{
    const auto number = value.toDouble(-1);
    return number >= 0 && number <= maximumTime && std::floor(number) == number ? int(number) : -1;
}

LyricLine fromSong(const QJsonObject &song, int position)
{
    const auto lines = song.value("qrc_data").toArray();
    if (lines.size() > 8192) return {};
    int latest = -1, until = -1;
    LyricTimeline cues;
    for (const auto &entry : lines) {
        const auto line = entry.toObject();
        const int start = milliseconds(line.value("start_time_ms"));
        if (start < 0 || !line.value("content").isString() || cues.contains(start)) continue;
        auto content = line.value("content").toString().trimmed();
        if (content.size() > 1024 || content.contains('\n') || content.contains('\r')) content.clear();
        cues.insert(start, {content, {}});
        if (start > position || start <= latest) continue;
        latest = start;
        const int duration = milliseconds(line.value("duration_ms"));
        until = duration > 0 ? start + duration : -1;
    }
    if (!cues.isEmpty()) {
        const auto next = cues.upperBound(position);
        if (until >= 0 && (next == cues.cend() || until < next.key())) cues.insert(until, {});
        return Lyrics::at(cues, position, QStringLiteral("QQMusicMonitor"));
    }
    return Lyrics::timedText(song.value("lyrics").toString(), position);
}

}

MonitorFeed::MonitorFeed(QObject *parent) : QObject(parent)
{
    network_.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, &MonitorFeed::poll);
}

MonitorFeed::~MonitorFeed()
{
    cancel();
}

void MonitorFeed::cancel()
{
    timer_.stop();
    if (!reply_) return;
    reply_->disconnect(this);
    reply_->abort();
    reply_->deleteLater();
    reply_ = nullptr;
}

void MonitorFeed::setPort(quint16 port)
{
    if (port == port_) return;
    cancel();
    port_ = port;
    retryMs_ = 600;
    if (port_) timer_.start(0);
    publish(false);
}

LyricLine MonitorFeed::current(const QString &title, const QString &artist) const
{
    if (!connected_ || title_.isEmpty() || artist_.isEmpty() ||
        title_ != normalized(title) || artist_ != normalized(artist)) return {};
    return line_;
}

void MonitorFeed::poll()
{
    if (!port_ || reply_) return;
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/api/current").arg(port_)));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("Accept-Encoding", "identity");
    reply_ = network_.get(request);
    reply_->setReadBufferSize(maximumBytes + 1);
    connect(reply_, &QNetworkReply::metaDataChanged, this, [this] {
        if (reply_->header(QNetworkRequest::ContentLengthHeader).toLongLong() > maximumBytes)
            reply_->abort();
    });
    connect(reply_, &QNetworkReply::readyRead, this, [this] {
        if (reply_->bytesAvailable() > maximumBytes) reply_->abort();
    });
    connect(reply_, &QNetworkReply::finished, this, &MonitorFeed::finish);
    QTimer::singleShot(1000, reply_, &QNetworkReply::abort);
}

void MonitorFeed::finish()
{
    auto *reply = reply_;
    reply_ = nullptr;
    reply->deleteLater();
    QJsonObject song;
    if (reply->error() == QNetworkReply::NoError &&
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200 &&
        reply->bytesAvailable() <= maximumBytes)
        song = QJsonDocument::fromJson(reply->read(maximumBytes + 1)).object();
    int position = milliseconds(song.value("current_time_ms"));
    if (!song.contains("current_time_ms")) {
        const int seconds = milliseconds(song.value("current_time"));
        if (seconds >= 0 && seconds <= maximumTime / 1000) position = seconds * 1000;
    }
    if (!song.value("title").isString() || !song.value("artist").isString() || position < 0) {
        timer_.start(retryMs_);
        retryMs_ = qMin(6000, retryMs_ * 2);
        publish(false);
        return;
    }
    retryMs_ = 600;
    timer_.start(300);
    const auto title = normalized(song.value("title").toString());
    const auto artist = normalized(song.value("artist").toString());
    publish(true, title, artist, title.isEmpty() || artist.isEmpty() ? LyricLine{} : fromSong(song, position));
}

void MonitorFeed::publish(bool connected, QString title, QString artist, LyricLine line)
{
    if (line.text.size() > 1024 || line.text.contains('\n') || line.text.contains('\r')) line.text.clear();
    if (connected == connected_ && title == title_ && artist == artist_ &&
        line.source == line_.source && line.text == line_.text && line.startMs == line_.startMs &&
        line.endMs == line_.endMs && line.previous == line_.previous && line.next == line_.next &&
        line.offsets == line_.offsets) return;
    connected_ = connected;
    title_ = title;
    artist_ = artist;
    line_ = line;
    emit changed();
}

}
