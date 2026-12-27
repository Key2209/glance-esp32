#include "adapters/windows/Smtc.h"
#include "adapters/windows/QqMusic.h"
#include "app/UsbMonitor.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QImage>
#include <iostream>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using glance::NowPlaying;
    using glance::Artwork;
    if (app.arguments().contains("--live")) {
        glance::Smtc system;
        QElapsedTimer timer;
        for (int index = 0; index < 10; ++index) {
            timer.start();
            const auto observed = system.sample(true);
            auto sampleMs = timer.restart();
            const auto window = glance::QqMusic::current();
            std::cout << "sample " << index << " ms=" << sampleMs << " system="
                      << !observed.session.isEmpty() << " cover=" << observed.art.pixels.size()
                      << " positionMs=" << observed.positionMs << " playing=" << observed.playing
                      << " uiMs=" << timer.elapsed() << " match=" << (window.title == observed.title &&
                          window.artist == observed.artist && !window.title.isEmpty())
                      << " uiKnown=" << window.playbackKnown << " uiPlaying=" << window.playing
                      << " uiPosition=" << window.position << " uiDuration=" << window.duration
                      << " nativeSeek=" << observed.nativeSeek << " uiSeek=" << !window.seekBounds.isEmpty()
                      << std::endl;
            QThread::msleep(300);
        }
        return 0;
    }
    QJsonObject sample{{"code", "OK"}, {"session", "a"}, {"app", "QQMusic.exe"}, {"title", "Test"},
                       {"positionMs", 3738}, {"durationMs", 257531}, {"ageMs", 4000}, {"rate", 1.5},
                       {"playing", false}, {"canToggle", true}, {"canNext", true}};
    auto track = NowPlaying::fromSystem(sample);
    CHECK(track.qq() && track.duration == 257 && track.position == 3 && track.positionMs == 3738);
    glance::QqMusic window;
    window.title = "Test";
    window.playbackKnown = true;
    window.playing = true;
    window.duration = 257;
    window.position = 86;
    window.seekBounds = {15, 10, 720, 6};
    CHECK(track.canSeekWindow(window));
    auto reconciled = track;
    reconciled.reconcileQQ(window, 230);
    CHECK(reconciled.playing && !reconciled.windowToggle && reconciled.supports("SEEK"));
    CHECK(reconciled.positionMs == 86230 && reconciled.position == 86);
    window.playing = false;
    reconciled.reconcileQQ(window, 900);
    CHECK(!reconciled.playing && reconciled.positionMs == 86000);
    auto noNativeToggle = track;
    noNativeToggle.flags &= ~NowPlaying::Toggle;
    noNativeToggle.reconcileQQ(window, 0);
    CHECK(noNativeToggle.windowToggle && noNativeToggle.supports("TOGGLE"));
    window.artist = "someone else";
    CHECK(!track.canSeekWindow(window));
    reconciled = track;
    reconciled.reconcileQQ(window, 0);
    CHECK(!reconciled.supports("SEEK") && reconciled.positionMs == 3738);
    window.artist.clear();
    window.duration = 500;
    CHECK(!track.canSeekWindow(window));
    reconciled.reconcileQQ(window, 0);
    CHECK(!reconciled.supports("SEEK") && reconciled.positionMs == 3738);
    CHECK(track.supports("TOGGLE") && !track.supports("PREV") && track.supports("NEXT"));
    CHECK(!track.supports("SEEK") && !track.nativeSeek);
    sample["playing"] = true;
    sample["canSeek"] = true;
    track = NowPlaying::fromSystem(sample);
    CHECK(track.position == 9 && track.positionMs == 9738 && track.nativeSeek && track.supports("SEEK"));
    CHECK(!track.needsWindowTimeline(350) && track.needsWindowTimeline(2000));
    auto stale = track;
    stale.playing = false;
    CHECK(!stale.needsWindowTimeline(60000));
    stale.advance(650);
    CHECK(stale.positionMs == 9738);
    stale.flags &= ~NowPlaying::Toggle;
    CHECK(stale.needsWindowTimeline(100));
    glance::MediaSample delayed;
    delayed.media = track;
    delayed.localLines = glance::Lyrics::timeline("[00:09]first\n[00:10]second\n[00:13]third");
    delayed.selectLocalLine(200);
    CHECK(delayed.media.positionMs == 10038 && delayed.media.position == 10);
    CHECK(delayed.line.text == "second" && delayed.nextDelay() == 1975);
    delayed.compensateAck(20);
    CHECK(delayed.media.positionMs == 10068);
    delayed.compensateAck(700);
    CHECK(delayed.media.positionMs == 10999 && delayed.media.position == 10);
    delayed.media.session.clear();
    delayed.media.rate = 1;
    delayed.line.nextMs = 11030;
    CHECK(delayed.nextDelay() == 31);
    delayed.media.positionMs = 10979;
    delayed.line.endMs = 10990;
    delayed.compensateAck(50);
    CHECK(delayed.media.positionMs == 10990);
    delayed.media.playing = false;
    CHECK(delayed.nextDelay() < 0);
    delayed.media.playing = true;
    delayed.line.nextMs = 10990;
    CHECK(delayed.nextDelay() < 0);
    delayed.media.advance(300000);
    CHECK(delayed.media.positionMs == 257531);
    sample["positionMs"] = 256555;
    CHECK(NowPlaying::fromSystem(sample).positionMs == 257531);
    sample["ageMs"] = -50;
    CHECK(NowPlaying::fromSystem(sample).positionMs == 256555);
    sample["positionMs"] = -100;
    CHECK(NowPlaying::fromSystem(sample).positionMs == 0);
    sample["positionMs"] = 3738;
    sample["durationMs"] = 0;
    CHECK(NowPlaying::fromSystem(sample).positionMs == 0);
    CHECK(!NowPlaying::fromSystem(sample).nativeSeek && !NowPlaying::fromSystem(sample).duration);
    sample["durationMs"] = 70000000;
    CHECK(!NowPlaying::fromSystem(sample).duration);
    sample["session"] = "";
    CHECK(NowPlaying::fromSystem(sample).title.isEmpty());
    sample["session"] = "b";
    sample["app"] = "Tencent.QQMusic";
    CHECK(NowPlaying::fromSystem(sample).qq());
    sample["app"] = "AnotherPlayer";
    CHECK(!NowPlaying::fromSystem(sample).qq());
    sample["code"] = "NO_PLAYER";
    CHECK(NowPlaying::fromSystem(sample).title.isEmpty());

    QImage image(180, 160, QImage::Format_RGB32);
    image.fill(Qt::red);
    QBuffer buffer;
    CHECK(buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "PNG"));
    const auto art = Artwork::decode(buffer.data(), "key");
    CHECK(art.key == "key" && art.url.startsWith("data:image/png;base64,"));
    CHECK(art.id.size() == 8 && art.id != "00000000" && art.pixels.size() == 18432);
    CHECK(art.pixels.left(2) == QByteArray::fromHex("00f8"));
    CHECK(art.jpeg.size() <= 24000 && QImage::fromData(art.jpeg).size() == QSize(320, 320));
    CHECK(art.jpeg.contains(QByteArray::fromHex("ffc0")) && !art.jpeg.contains(QByteArray::fromHex("ffc2")));
    const auto base = QColor(QString::fromLatin1('#' + art.base));
    const auto accent = QColor(QString::fromLatin1('#' + art.accent));
    CHECK(base.red() > base.green() && accent.red() > accent.green());
    CHECK(accent.lightness() - base.lightness() > 130);
    const auto palette = [](QColor backdrop, QColor center) {
        QImage cover(96, 96, QImage::Format_RGB32);
        cover.fill(backdrop);
        for (int row = 24; row < 72; ++row)
            for (int column = 24; column < 72; ++column)
                cover.setPixelColor(column, row, center);
        QBuffer data;
        data.open(QIODevice::WriteOnly);
        cover.save(&data, "PNG");
        return Artwork::decode(data.data(), "palette");
    };
    const auto sea = palette(QColor("#126889"), QColor("#ffbc36"));
    const auto midnight = QColor(QString::fromLatin1('#' + sea.base));
    const auto amber = QColor(QString::fromLatin1('#' + sea.accent));
    CHECK(midnight.blue() > midnight.red() && qGray(midnight.rgb()) < 85);
    CHECK(amber.red() > amber.blue() && qGray(amber.rgb()) >= 188);
    CHECK(palette(Qt::white, Qt::black).base != palette(Qt::black, Qt::white).base);
    CHECK(art.id == Artwork::decode(buffer.data(), "other-session").id);
    CHECK(Artwork::decode("bad", "key").id == "00000000");
    CHECK(Artwork::decode(QByteArray(2097153, '0'), "key").pixels.isEmpty());
    CHECK(Artwork::decode(buffer.data(), "").pixels.isEmpty());
    glance::MediaSample packet;
    packet.media.positionMs = 2299;
    packet.line = glance::Lyrics::timedText("[00:01]P\n[00:02]abc\n[00:03.5]N", packet.media.positionMs);
    packet.prepareLyric();
    const auto payload = QByteArray::fromHex("50004e000000f401e803");
    unsigned check = 0;
    for (unsigned char byte : payload) check = (check * 31 + byte) & 65535;
    CHECK(packet.syncFrame("1234abcd 1") ==
          "GL1 SYNC 1234abcd 1 2299 2000 3500 273b52 a4e6d6 " + QByteArray::number(check) +
          ' ' + payload.toHex() + '\n');
    packet.line = {};
    packet.prepareLyric();
    CHECK(packet.syncFrame("1234abcd 2") == "GL1 SYNC 1234abcd 2 2299 0 0 273b52 a4e6d6 0 0000\n");
    packet.line = glance::Lyrics::timedText(
        QStringLiteral("[00:02]") + QString(383, 'x') + QStringLiteral("爱\n[00:03]") + QString(90, QChar(0x4e00)),
        packet.media.positionMs);
    packet.prepareLyric();
    CHECK(packet.line.text.length() == 383 && packet.line.offsets.size() == 383);
    const auto clipped = QByteArray::fromHex(packet.syncFrame("1234abcd 3").trimmed().split(' ').last());
    CHECK(clipped.size() == 1 + 192 + 1 + 383 * 2 && clipped.at(193) == 0);
    return 0;
}
