#include "adapters/windows/QqLyrics.h"
#include "adapters/windows/Smtc.h"
#include <QCoreApplication>
#include <QJsonObject>
#include <QTimer>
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
    using glance::QqLyrics;
    using glance::Lyrics;
    const QJsonArray items{
        QJsonObject{{"name", "Track (Live)"}, {"singer", "Singer"}, {"mid", "000000001"}},
        QJsonObject{{"name", "Track"}, {"singer", "Other"}, {"mid", "000000002"}},
        QJsonObject{{"name", "Track"}, {"singer", "Singer"}, {"mid", "000000003"}},
        QJsonObject{{"name", "Track"}, {"singer", "Singer / Other"}, {"mid", "000000004"}}
    };
    CHECK(QqLyrics::match(items, " track ", "Singer") == "000000003");
    CHECK(QqLyrics::match(items, "Track", "Other & Singer") == "000000004");
    CHECK(QqLyrics::match(items, "Track", "Guest").isEmpty());
    CHECK(QqLyrics::match(items, "Track", "").isEmpty());
    CHECK(QqLyrics::match(items, "Track (Remix)", "Singer").isEmpty());
    const QJsonArray editions{
        QJsonObject{{"name", "Track"}, {"singer", "Singer"}, {"mid", "000000011"}, {"album", "Other"}},
        QJsonObject{{"name", "Track"}, {"singer", "Singer"}, {"mid", "000000012"},
                    {"album", "Wanted"}, {"interval", "245"}},
        QJsonObject{{"name", "Track"}, {"singer", "Singer"}, {"mid", "000000013"},
                    {"album", "Wanted"}, {"interval", 208}}
    };
    CHECK(QqLyrics::matches(editions, "Track", "Singer", "wanted", 209) ==
          QStringList({"000000013", "000000011"}));
    CHECK(QqLyrics::match(items, "Track【Live】", "Singer") == "000000001");
    CHECK(QqLyrics::match(items, "Track (feat. Other)", "Singer") == "000000004");
    CHECK(QqLyrics::match(items, "Track", "Singer、Other") == "000000004");
    CHECK(QqLyrics::match(items, "Track (Instrumental)", "Singer").isEmpty());
    const QJsonArray albumItems{QJsonObject{{"songInfo", QJsonObject{
        {"name", "Track"}, {"title", "Track (Live)"}, {"interval", 284}, {"mid", "0123456789"},
        {"album", QJsonObject{{"name", "H2O＋Concert"}}},
        {"singer", QJsonArray{QJsonObject{{"name", "Singer"}}}}
    }}}};
    CHECK(QqLyrics::albumTracks(albumItems, "Track (Live)", "Singer", "H2O+Concert", 285).size() == 1);
    CHECK(QqLyrics::albumTracks(albumItems, "Track", "Singer", "H2O+Concert", 284).isEmpty());
    CHECK(QqLyrics::albumTracks(albumItems, "Track (Live)", "Other", "H2O+Concert", 284).isEmpty());
    CHECK(QqLyrics::albumTracks(albumItems, "Track (Live)", "Singer", "Other", 284).isEmpty());
    CHECK(QqLyrics::albumTracks(albumItems, "Track (Live)", "Singer", "H2O+Concert", 244).isEmpty());
    const QJsonArray versions{
        QJsonObject{{"name", "歌名 (《电影》主题曲)"}, {"singer", "歌手"}, {"mid", "000000002"}},
        QJsonObject{{"name", "歌名"}, {"singer", "歌手"}, {"mid", "000000003"}},
        QJsonObject{{"name", "歌名"}, {"singer", "歌手"}, {"mid", "000000003"}},
        QJsonObject{{"name", "歌名"}, {"singer", "歌手"}, {"mid", "../badmid"}}
    };
    CHECK(QqLyrics::matches(versions, "歌名", "歌手") == QStringList({"000000003", "000000002"}));
    CHECK(QqLyrics::match(versions, "歌名", "歌手 (Artist)") == "000000002");
    CHECK(QqLyrics::match(versions, "歌名 (Live)", "歌手").isEmpty());
    const QJsonArray duet{
        QJsonObject{{"name", "珊瑚海"}, {"singer", "周杰伦/DJ梁心颐"}, {"mid", "000000001"}},
        QJsonObject{{"name", "珊瑚海"}, {"singer", "周杰伦/Cover梁心颐"}, {"mid", "000000002"}},
        QJsonObject{{"name", "珊瑚海"}, {"singer", "Lara梁心颐/周杰伦"}, {"mid", "000000003"}},
        QJsonObject{{"name", "珊瑚海"}, {"singer", "周杰伦/梁心颐"}, {"mid", "000000004"}}
    };
    CHECK(QqLyrics::matches(duet, "珊瑚海", "周杰伦、梁心颐") == QStringList({"000000004", "000000003"}));
    CHECK(QqLyrics::match(duet, "珊瑚海", "周杰伦、心颐").isEmpty());
    CHECK(QqLyrics::match(duet, "珊瑚海", "其他人、梁心颐").isEmpty());
    CHECK(QqLyrics::match(duet, "珊瑚海", "周杰伦").isEmpty());
    CHECK(QqLyrics::match(duet, "珊瑚海 (Live)", "周杰伦、梁心颐").isEmpty());
    CHECK(QqLyrics::match({QJsonObject{{"name", "歌名"}, {"singer", "Lara梁心颐"}, {"mid", "000000005"}}},
                          "歌名", "梁心颐").isEmpty());
    const QByteArray timed = u8"[offset:50]\n[00:01.300]测试甲\n[00:02.350]\n[00:03]测试乙 &amp; 结束";
    const auto lines = QqLyrics::decode(QString::fromLatin1(timed.toBase64()), 10);
    CHECK(lines.size() == 3);
    CHECK(lines == QqLyrics::decode(QString::fromUtf8(timed), 10));
    CHECK(Lyrics::at(lines, 1249, "test").nextMs == 1250);
    CHECK(Lyrics::at(lines, 1250, "test").text == QStringLiteral("测试甲"));
    CHECK(Lyrics::at(lines, 2300, "test").text.isEmpty());
    CHECK(Lyrics::at(lines, 2950, "test").text == QStringLiteral("测试乙 & 结束"));
    CHECK(Lyrics::at(lines, 2950, "test").nextMs == -1);
    CHECK(QqLyrics::decode("not LRC", 10).isEmpty());
    CHECK(QqLyrics::decode("[03:00]wrong version", 50).isEmpty());
    CHECK(QqLyrics::decode("00ABCDEF67890", 10).isEmpty());
    CHECK(QqLyrics::decode("[00:00]\n[00:05] \n[00:08]", 10).isEmpty());
    CHECK(QqLyrics::decode("[00:00]start\n[99:59]", 10).size() == 1);
    CHECK(QqLyrics::decode(QString::fromLatin1(timed.toBase64().insert(12, "\r\n")), 10) == lines);
    if (app.arguments().contains("--sample")) {
        QqLyrics online;
        const auto read = [&] {
            return online.current(QStringLiteral("晴天"), QStringLiteral("周杰伦"), {}, 65000, 269);
        };
        QObject::connect(&online, &QqLyrics::changed, &app, &QCoreApplication::quit);
        QTimer::singleShot(20000, &app, &QCoreApplication::quit);
        read();
        app.exec();
        const auto line = read();
        CHECK(!line.source.isEmpty() && !line.text.isEmpty());
        CHECK(!line.offsets.isEmpty());
        online.reset();
        CHECK(read().text == line.text);
        std::cout << "QQ sample matched and cached, offsets=" << line.offsets.size() << std::endl;
        return 0;
    }
    if (!app.arguments().contains("--live")) return 0;
    glance::Smtc smtc;
    const auto media = smtc.sample(true);
    CHECK(media.qq() && media.duration > 0 && !media.artist.isEmpty());
    QqLyrics online;
    const auto line = [&] {
        return online.current(media.title, media.artist, media.album, media.positionMs, media.duration);
    };
    QObject::connect(&online, &QqLyrics::changed, &app, &QCoreApplication::quit);
    QTimer::singleShot(20000, &app, &QCoreApplication::quit);
    line();
    app.exec();
    const auto result = line();
    std::cout << "QQ Music session=" << !media.session.isEmpty() << " playing=" << media.playing
              << " position=" << media.positionMs << " duration=" << media.duration
              << " matched=" << !result.source.isEmpty() << " bytes=" << result.text.toUtf8().size()
              << " status=" << online.status().toUtf8().constData() << std::endl;
    CHECK(!result.source.isEmpty());
    return 0;
}
