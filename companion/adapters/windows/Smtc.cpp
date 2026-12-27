#include "Smtc.h"
#include "MediaControl.h"
#include "QqMusic.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QEventLoop>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonDocument>
#include <QTimer>

namespace glance {
namespace {

void extractPalette(const QImage &sample, Artwork &art)
{
    struct Family {
        int weight = 0, hueSum = 0, saturationSum = 0, valueSum = 0;
        int hue() const { return (hueSum / weight + 360) % 360; }
        int saturation() const { return saturationSum / weight; }
        int value() const { return valueSum / weight; }
    };
    Family hues[24];
    int light = 0, samples = 0;
    for (int row = 0; row < sample.height(); row += 2) {
        for (int column = 0; column < sample.width(); column += 2) {
            const auto pixel = sample.pixelColor(column, row);
            if (pixel.alpha() < 128) continue;
            light += qGray(pixel.rgb());
            ++samples;
            const int saturation = pixel.hsvSaturation();
            if (saturation < 26 || pixel.value() < 28) continue;
            const int hue = pixel.hsvHue();
            const bool edge = column < 18 || column >= 78 || row < 18 || row >= 78;
            const bool skinTone = hue >= 12 && hue <= 44 && saturation < 166;
            const int chroma = saturation * pixel.value() / 255;
            const int weight = (chroma + 13) * (edge ? 3 : 2) / (skinTone ? 2 : 1);
            for (int offset : {0, 1}) {
                const int bucket = (hue / 15 + offset) % 24;
                const int share = offset ? hue % 15 : 15 - hue % 15;
                const int vote = weight * share / 15;
                auto &family = hues[bucket];
                family.weight += vote;
                family.hueSum += (bucket == 0 && hue > 180 ? hue - 360 : hue) * vote;
                family.saturationSum += saturation * vote;
                family.valueSum += pixel.value() * vote;
            }
        }
    }
    const Family *dominant = &hues[0];
    for (const auto &family : hues)
        if (family.weight > dominant->weight) dominant = &family;
    const auto rgb = [](QColor color) { return color.name().mid(1).toLatin1(); };
    if (dominant->weight < 2400) {
        const int shade = 27 + light / qMax(1, samples) / 6;
        art.base = rgb(QColor(shade, shade + 3, shade + 9));
        art.accent = "e0eaf6";
        return;
    }
    const int hue = dominant->hue();
    const int saturation = qBound(108, 70 + dominant->saturation() * 3 / 4, 215);
    const int luminance = qGray(QColor::fromHsv(hue, saturation, 255).rgb());
    const int value = qMin(80 + dominant->value() / 5 + (155 - luminance) / 6, 80 * 255 / luminance);
    const QColor base = QColor::fromHsv(hue, saturation, value);
    art.base = rgb(base);

    const Family *highlight = dominant;
    qint64 best = 0;
    for (const auto &family : hues) {
        if (family.weight < dominant->weight / 12) continue;
        const int delta = qAbs(family.hue() - hue);
        const int distance = qMin(delta, 360 - delta);
        if (distance < 40) continue;
        const qint64 score = qint64(family.weight) * (family.value() + 72) * qMin(110, distance);
        if (score > best) {
            highlight = &family;
            best = score;
        }
    }
    int tint = qBound(85, 62 + highlight->saturation() / 2, 184);
    QColor accent = QColor::fromHsv(highlight->hue(), tint, 255);
    while (qGray(accent.rgb()) < 188 || (highlight == dominant && accent.lightness() - base.lightness() <= 130)) {
        tint -= 4;
        accent = QColor::fromHsv(highlight->hue(), tint, 255);
    }
    art.accent = rgb(accent);
}

QByteArray encodeCover(const QImage &square)
{
    const auto cover = square.scaled(320, 320, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_RGB32);
    for (int quality : {86, 76, 64, 50, 38, 26}) {
        QBuffer output;
        output.open(QIODevice::WriteOnly);
        QImageWriter writer(&output, "jpeg");
        writer.setQuality(quality);
        writer.setProgressiveScanWrite(false);
        if (!writer.write(cover)) return {};
        if (output.size() <= 24000) return output.data();
    }
    return {};
}

}

Artwork Artwork::decode(const QByteArray &image, const QString &key)
{
    Artwork result;
    if (image.isEmpty() || image.size() > 2 * 1024 * 1024 || key.isEmpty()) return result;
    QBuffer input;
    input.setData(image);
    input.open(QIODevice::ReadOnly);
    QImageReader reader(&input);
    const auto size = reader.size();
    if (size.isEmpty() || size.width() > 8192 || size.height() > 8192 ||
        qint64(size.width()) * size.height() > 24000000) return result;
    reader.setScaledSize(size.scaled(384, 384, Qt::KeepAspectRatio));
    const auto cover = reader.read();
    if (cover.isNull()) return result;
    const int side = qMin(cover.width(), cover.height());
    const auto square = cover.copy((cover.width() - side) / 2, (cover.height() - side) / 2, side, side);
    QBuffer encoded;
    encoded.open(QIODevice::WriteOnly);
    if (!square.save(&encoded, "PNG")) return result;
    result.url = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(encoded.data().toBase64());
    const auto thumbnail = square.scaled(96, 96, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const auto small = thumbnail.convertToFormat(QImage::Format_RGB16);
    if (small.isNull()) return {};
    extractPalette(thumbnail, result);
    result.jpeg = encodeCover(square);
    result.pixels = QByteArray(reinterpret_cast<const char *>(small.constBits()), 96 * 96 * 2);
    quint32 id = 2166136261u;
    for (unsigned char byte : result.pixels) id = (id ^ byte) * 16777619u;
    result.id = QByteArray::number(id ? id : 1u, 16).rightJustified(8, '0');
    result.key = key;
    return result;
}

bool NowPlaying::supports(const QString &verb) const
{
    if (verb == "TOGGLE") return flags & Toggle;
    if (verb == "PREV") return flags & Previous;
    if (verb == "NEXT") return flags & Next;
    if (verb == "SEEK") return flags & Seek;
    return verb == "STOP" && !session.isEmpty();
}

bool NowPlaying::canSeekWindow(const QqMusic &window) const
{
    return qq() && !window.seekBounds.isEmpty() && window.title == title && window.artist == artist &&
           window.duration > 0 && qAbs(window.duration - duration) <= 1;
}

bool NowPlaying::needsWindowTimeline(qint64 ageMs) const
{
    return qq() && (session.isEmpty() || !duration || !(flags & Toggle) ||
                    (playing && (ageMs < 0 || ageMs > 1800)));
}

void NowPlaying::advance(int elapsedMs, int limitMs)
{
    if (!playing || elapsedMs <= 0 || duration <= 0) return;
    const int limit = qMin(durationMs > 0 ? durationMs : duration * 1000, limitMs);
    const int delta = qRound(qMin(elapsedMs, 65535000) * rate);
    positionMs = qMax(positionMs, qMin(limit, positionMs + delta));
    position = positionMs / 1000;
}

void NowPlaying::reconcileQQ(const QqMusic &window, int elapsedMs)
{
    if (!qq() || title.isEmpty() || window.title != title || window.artist != artist ||
        window.duration <= 0 || (duration && qAbs(window.duration - duration) > 1)) return;
    if (!duration) {
        duration = window.duration;
        durationMs = duration * 1000;
    }
    if (!window.seekBounds.isEmpty()) flags |= Seek;
    const bool correctedPause = window.playbackKnown && !window.playing && playing;
    if (window.playbackKnown) {
        windowToggle = !(flags & Toggle);
        playing = window.playing;
        flags |= Toggle;
    }
    const int expected = window.position * 1000 + (playing ? qRound(elapsedMs * rate) : 0);
    if (correctedPause || positionMs < expected - 850 || positionMs > expected + 1500) {
        positionMs = qBound(0, expected, duration * 1000);
        position = positionMs / 1000;
    }
}

NowPlaying NowPlaying::fromSystem(const QJsonObject &data)
{
    if (data["code"] != "OK") return {};
    NowPlaying media;
    media.session = data["session"].toString();
    media.app = data["app"].toString();
    media.title = data["title"].toString();
    media.artist = data["artist"].toString();
    media.album = data["album"].toString();
    if (media.session.isEmpty() || media.title.trimmed().isEmpty()) return {};
    media.playing = data["playing"].toBool();
    const double duration = data["durationMs"].toDouble();
    if (duration > 0 && duration <= 65535000) {
        double position = data["positionMs"].toDouble();
        const double age = data["ageMs"].toDouble(-1);
        const double rate = data["rate"].toDouble(1);
        if (media.playing && rate > 0 && rate <= 16) media.rate = rate;
        if (media.playing && age > 0 && age <= duration && rate > 0 && rate <= 16)
            position += age * media.rate;
        media.durationMs = int(duration);
        media.duration = qMax(1, int(duration / 1000));
        media.positionMs = int(qBound(0.0, position, duration));
        media.position = media.positionMs / 1000;
        media.nativeSeek = data["canSeek"].toBool();
    }
    media.flags = (data["canPrevious"].toBool() ? Previous : 0) |
                  (data["canToggle"].toBool() ? Toggle : 0) |
                  (data["canNext"].toBool() ? Next : 0) | (media.nativeSeek ? Seek : 0);
    return media;
}

Smtc::Smtc() : bridge_(new QProcess)
{
    bridge_->moveToThread(&thread_);
    QObject::connect(bridge_, &QProcess::readyReadStandardError, bridge_, [this] {
        if (bridge_->readAllStandardError().contains("GLANCE_CHANGED")) emit mediaChanged();
    });
    QObject::connect(&thread_, &QThread::finished, bridge_, &QObject::deleteLater);
    thread_.start();
}

Smtc::~Smtc()
{
    QMetaObject::invokeMethod(bridge_, [this] {
        if (bridge_->state() == QProcess::NotRunning) return;
        bridge_->closeWriteChannel();
        if (!bridge_->waitForFinished(400)) {
            bridge_->kill();
            bridge_->waitForFinished(500);
        }
    }, Qt::BlockingQueuedConnection);
    thread_.quit();
    thread_.wait();
}

QJsonObject Smtc::exchange(const QJsonObject &request)
{
    QJsonObject response;
    QMetaObject::invokeMethod(bridge_, [this, &request, &response] {
        if (bridge_->state() == QProcess::NotRunning) {
            if (request["op"] != "sample" || (retry_.isValid() && retry_.elapsed() < 5000)) return;
            retry_.start();
            bridge_->start(QCoreApplication::applicationDirPath() + "/GlanceSmtc.exe", QStringList{});
            if (!bridge_->waitForStarted(1200)) return;
        }
        const auto message = QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n';
        QEventLoop loop;
        QTimer timeout;
        timeout.setSingleShot(true);
        QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(bridge_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                         &loop, &QEventLoop::quit);
        QObject::connect(bridge_, &QProcess::readyReadStandardOutput, &loop, [&] {
            if (bridge_->canReadLine() || bridge_->bytesAvailable() > 3000000) loop.quit();
        });
        if (bridge_->write(message) == message.size()) {
            timeout.start(3500);
            if (!bridge_->canReadLine()) loop.exec();
            if (bridge_->canReadLine() && bridge_->bytesAvailable() <= 3000000) {
                response = QJsonDocument::fromJson(bridge_->readLine()).object();
                if (response.contains("code")) return;
            }
        }
        bridge_->kill();
        bridge_->waitForFinished(500);
        bridge_->readAllStandardOutput();
        retry_.start();
    }, Qt::BlockingQueuedConnection);
    return response;
}

NowPlaying Smtc::sample(bool preferQQ)
{
    QMutexLocker locker(&mediaLock_);
    const auto data = exchange({{"op", "sample"}, {"knownCover", cached_.key}, {"preferQQ", preferQQ}});
    auto media = NowPlaying::fromSystem(data);
    media.sampledAt.start();
    const bool refresh = refreshQQ_.exchange(false);
    if (media.session.isEmpty() || (preferQQ && !media.qq())) {
        if (!seekSession_.isEmpty() || !seekProbe_.isValid() || seekProbe_.elapsed() >= 1000 || refresh) {
            lastWindow_ = QqMusic::current();
            seekSession_.clear();
            seekProbe_.start();
        }
        const auto &legacy = lastWindow_;
        if (!legacy.title.isEmpty()) {
            media = {};
            media.sampledAt.start();
            media.app = QStringLiteral("QQMusic.exe");
            media.title = legacy.title;
            media.artist = legacy.artist;
            media.position = legacy.position;
            media.positionMs = legacy.position * 1000;
            media.duration = legacy.duration;
            media.durationMs = media.duration * 1000;
            media.playing = legacy.playing;
            media.advance(int(seekProbe_.elapsed()));
            media.flags = NowPlaying::Previous | NowPlaying::Next |
                          (legacy.playbackKnown ? NowPlaying::Toggle : 0) |
                          (legacy.seekBounds.isEmpty() ? 0 : NowPlaying::Seek);
        }
    }
    if (media.session.isEmpty()) {
        cached_ = {};
        seekSession_.clear();
        return media;
    }
    const auto key = data["coverKey"].toString();
    if (key.isEmpty()) cached_ = {};
    else if (cached_.key != key)
        cached_ = Artwork::decode(QByteArray::fromBase64(data["cover"].toString().toLatin1()), key);
    media.art = cached_;
    if (media.qq()) {
        const bool changed = seekSession_ != media.session || seekTitle_ != media.title ||
                             seekArtist_ != media.artist;
        const bool transition = observedPlaying_ != media.playing;
        const bool stale = media.needsWindowTimeline(data["ageMs"].toInteger(-1));
        const bool verifyPause = !media.playing && !transition && !changed;
        const bool recovering = verifyPause && lastWindow_.playbackKnown && lastWindow_.playing;
        int interval = stale || recovering ? 2000 : verifyPause ? 10000 : 30000;
        if (!media.nativeSeek && !media.canSeekWindow(lastWindow_)) interval = qMin(interval, seekRetryMs_);
        const bool probe = changed || refresh || !seekProbe_.isValid() ||
                           (transition && (stale || !media.playing)) || seekProbe_.elapsed() >= interval;
        if (probe) {
            const bool retrying = !changed && !refresh && !media.canSeekWindow(lastWindow_);
            lastWindow_ = QqMusic::current();
            seekRetryMs_ = retrying && !media.canSeekWindow(lastWindow_) ? qMin(15000, 2 * seekRetryMs_) : 1500;
            seekSession_ = media.session;
            seekTitle_ = media.title;
            seekArtist_ = media.artist;
            seekProbe_.start();
        }
        observedPlaying_ = media.playing;
        if (stale || (verifyPause && lastWindow_.playbackKnown && lastWindow_.playing)) {
            media.advance(int(media.sampledAt.restart()));
            media.reconcileQQ(lastWindow_, int(seekProbe_.elapsed()));
        } else if (media.canSeekWindow(lastWindow_)) {
            media.flags |= NowPlaying::Seek;
        }
    } else {
        seekSession_.clear();
    }
    return media;
}

QString Smtc::execute(const NowPlaying &target, const QString &verb, int value)
{
    QMutexLocker locker(&mediaLock_);
    if (target.title.isEmpty()) return QStringLiteral("NO_PLAYER");
    if (!target.supports(verb) || (verb == "SEEK" && (value < 0 || value > target.duration)))
        return QStringLiteral("UNSUPPORTED");
    if (target.qq()) refreshQQ_.store(true);
    const auto windowControl = [&] {
        const auto result = MediaControl::execute(verb, value, target.title, target.artist, target.playing, target.duration);
        if (verb != "SEEK" || target.playing || target.session.isEmpty() ||
            (result != "OK" && result != "UNCONFIRMED")) return result;
        const auto actual = QqMusic::current();
        if (!actual.playbackKnown || actual.title != target.title || actual.artist != target.artist ||
            qAbs(actual.duration - target.duration) > 1 || qAbs(actual.position - value) > 3) return result;
        if (!actual.playing) return QStringLiteral("OK");
        const auto pause = exchange({{"op", "TOGGLE"}, {"session", target.session}, {"title", target.title},
                                     {"artist", target.artist}, {"wasPlaying", true}, {"windowVerified", true}});
        return pause["code"].toString() == "OK" ? QStringLiteral("OK") : QStringLiteral("UNCONFIRMED");
    };
    if (target.session.isEmpty() || (target.qq() && ((verb == "SEEK" && !target.nativeSeek) ||
                                                     (verb == "TOGGLE" && target.windowToggle)))) {
        if (!target.qq()) return QStringLiteral("NO_PLAYER");
        return windowControl();
    }
    const auto matched = [&target](const QqMusic &window) {
        return window.playbackKnown && window.title == target.title && window.artist == target.artist &&
               window.duration > 0 && qAbs(window.duration - target.duration) <= 1;
    };
    const bool toggleQQ = verb == "TOGGLE" && target.qq();
    const auto window = toggleQQ ? QqMusic::current() : QqMusic{};
    if (matched(window) && window.playing != target.playing) return QStringLiteral("OK");
    const auto reply = exchange({{"op", verb}, {"session", target.session}, {"title", target.title},
                                 {"artist", target.artist}, {"value", value}, {"wasPlaying", target.playing},
                                 {"windowVerified", matched(window)}});
    const auto code = reply["code"].toString();
    if (toggleQQ && code == "UNCONFIRMED") {
        const auto actual = QqMusic::current();
        if (matched(actual) && actual.playing != target.playing) return QStringLiteral("OK");
    }
    if (code == "UNSUPPORTED" && target.qq() && verb == "SEEK")
        return windowControl();
    if (code == "OK" || code == "FAILED" || code == "BUSY" || code == "NO_PLAYER" ||
        code == "UNSUPPORTED") return code;
    return QStringLiteral("UNCONFIRMED");
}

}
