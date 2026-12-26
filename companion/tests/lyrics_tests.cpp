#include "adapters/windows/Lyrics.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QSaveFile>
#include <iostream>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

static bool writeFile(const QString &path, const QByteArray &contents)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using glance::Lyrics;
    QTemporaryDir library;
    CHECK(library.isValid());
    CHECK(qputenv("GLANCE_LYRICS_DIR", library.path().toLocal8Bit()));
    CHECK(QDir(library.path()).mkdir("VipSongsDownload"));
    const auto song = library.filePath(QStringLiteral("VipSongsDownload/歌手 - 示例_H.lrc"));
    CHECK(writeFile(song, u8"\xef\xbb\xbf[ti:示例]\r\n[ar:歌手]\r\n"
                          "[00:03.250][00:12.25]首行\r\n"
                          "[00:07.5]<00:07.50>下一行\r\n[00:10]\r\n"
                          "[00:87]无效\r\n[offset:250]\r\n"));
    const auto line = [](int seconds) {
        return Lyrics::current(QStringLiteral("示例"), QStringLiteral("歌手"), seconds);
    };
    CHECK(line(-1).source.isEmpty());
    CHECK(!line(2).source.isEmpty() && line(2).text.isEmpty());
    CHECK(line(3).text == QStringLiteral("首行"));
    CHECK(line(7).text == QStringLiteral("首行"));
    CHECK(line(8).text == QStringLiteral("下一行"));
    CHECK(line(8).startMs == 7250 && line(8).endMs == 9750);
    CHECK(line(8).previous == QStringLiteral("首行") && line(8).next.isEmpty());
    CHECK(line(8).offsets == QVector<quint16>({0, 833, 1666}));
    CHECK(line(10).text.isEmpty());
    CHECK(line(10).offsets.isEmpty() && line(10).startMs == 0 && line(10).endMs == 0);
    CHECK(line(2).next == QStringLiteral("首行") && line(2).offsets.isEmpty());
    CHECK(line(12).text == QStringLiteral("首行"));
    CHECK(line(8).text == QStringLiteral("下一行"));
    CHECK(Lyrics::current(QStringLiteral("示例"), "Other", 4).source.isEmpty());
    CHECK(line(4).text == QStringLiteral("首行"));
    CHECK(writeFile(song, "[offset:-1000]\n[00:00]new\n"));
    CHECK(line(0).text.isEmpty() && line(1).text == "new");
    CHECK(QFile::remove(song));
    CHECK(line(1).source.isEmpty());
    CHECK(writeFile(library.filePath("GBK.lrc"), "[ar:Artist]\n[00:00]\xd6\xd0\xce\xc4\n"));
    CHECK(Lyrics::current("GBK", "artist", 0).text == QStringLiteral("中文"));
    CHECK(Lyrics::current("GBK", "Other", 0).source.isEmpty());
    CHECK(writeFile(library.filePath("Title - Artist.lrc"), "[ar:Other]\n[00:00]wrong\n"));
    CHECK(Lyrics::current("Title", "Artist", 0).source.isEmpty());
    CHECK(writeFile(library.filePath("Artist - Wrong.lrc"), "[ti:Other]\n[00:00]wrong\n"));
    CHECK(Lyrics::current("Wrong", "Artist", 0).source.isEmpty());
    CHECK(writeFile(library.filePath("Artist & Guest–Duet_HQ.lrc"),
                    "[ar:Guest/Artist]\r[ti:Duet]\r[00:00]first\r[00:01]second"));
    CHECK(Lyrics::current("Duet (feat. Guest)", "Artist", 1).text == "second");
    CHECK(Lyrics::current("Duet", "Artist", 1).source.isEmpty());
    CHECK(writeFile(library.filePath("Artist - Empty.lrc"), "[00:00]  \n[00:01]\n"));
    CHECK(Lyrics::current("Empty", "Artist", 0).source.isEmpty());
    CHECK(writeFile(library.filePath("Artist - Soundtrack.lrc"),
                    u8"[ti:Soundtrack (《示例》片尾曲)]\n[00:00]title"));
    CHECK(Lyrics::current("Soundtrack", "Artist", 0).text == "title");
    CHECK(Lyrics::current("Soundtrack (Live)", "Artist", 0).source.isEmpty());
    CHECK(writeFile(library.filePath("Artist - Wide.lrc"),
                    QByteArray::fromHex("fffe5b00300030003a00300030005d002d4e8765")));
    CHECK(Lyrics::current("Wide", "Artist", 0).text == QStringLiteral("中文"));
    const auto karaoke = Lyrics::timeline(QString::fromUtf8(
        u8"[offset:100]\n[00:00]intro\n[00:02]<00:02.10>你🌙<00:02.70>好a<00:03.10>\n[00:04]end"));
    const auto singing = Lyrics::at(karaoke, 2100, "test");
    CHECK(singing.text == QString::fromUtf8(u8"你🌙好a"));
    CHECK(singing.previous == "intro" && singing.next == "end");
    CHECK(singing.startMs == 1900 && singing.endMs == 3000 && singing.nextMs == 3900);
    CHECK(singing.offsets == QVector<quint16>({100, 400, 700, 900}));
    CHECK(Lyrics::at(karaoke, 10, "test").offsets.first() == 0);
    CHECK(Lyrics::at(karaoke, 4000, "test").offsets.isEmpty());
    CHECK(Lyrics::at(karaoke, 4000, "test", 4500).offsets == QVector<quint16>({0, 200, 400}));
    CHECK(Lyrics::timedText("[00:00]x\n[03:00]y", 50).offsets.isEmpty());
    CHECK(Lyrics::timedText("[00:00]a<00:00.40>b<00:00.20>c\n[00:01]d", 50).offsets ==
          QVector<quint16>({0, 400, 700}));
    glance::CurrentLyricFile live;
    const auto path = library.filePath("current_lyric.txt");
    live.setPath(path);
    CHECK(live.current("A", true).source.isEmpty());
    CHECK(writeFile(path, u8"\xef\xbb\xbf同步甲\r\n"));
    CHECK(live.current("A", true).text == QStringLiteral("同步甲"));
    CHECK(live.current("A", true).offsets.isEmpty());
    CHECK(live.current("A", false).text == QStringLiteral("同步甲"));
    QSaveFile replacement(path);
    CHECK(replacement.open(QIODevice::WriteOnly));
    CHECK(replacement.write(u8"同步乙") == 9 && replacement.commit());
    CHECK(live.current("A", true).text == QStringLiteral("同步乙"));
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(live.current("B", false).source.isEmpty());
    CHECK(writeFile(path, QByteArray::fromHex("fffe2d4e8765")));
    CHECK(live.current("B", false).text == QStringLiteral("中文"));
    CHECK(live.current({}, true).source.isEmpty());
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(writeFile(path, ""));
    const auto cleared = live.current("B", true);
    CHECK(cleared.text.isEmpty() && !cleared.source.isEmpty());
    CHECK(writeFile(path, "alpha\nbeta"));
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(writeFile(path, QByteArray::fromHex("f09f")));
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(writeFile(path, QByteArray::fromHex("fffe00d8")));
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(writeFile(path, QByteArray(4097, 'a')));
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(writeFile(path, "stale"));
    QFile old(path);
    CHECK(old.open(QIODevice::ReadWrite));
    CHECK(old.setFileTime(QDateTime::currentDateTime().addSecs(-60), QFileDevice::FileModificationTime));
    old.close();
    CHECK(live.current("B", false).source.isEmpty());
    CHECK(QFile::remove(path));
    CHECK(live.current("B", true).source.isEmpty());
    CHECK(writeFile(path, "back"));
    CHECK(live.current("B", true).text == "back");
    live.setPath({});
    CHECK(live.current("B", true).source.isEmpty());
    QTemporaryDir alternate;
    CHECK(alternate.isValid());
    CHECK(writeFile(alternate.filePath("Artist - Wide.lrc"), "[00:00]alternate\n"));
    CHECK(Lyrics::current("Wide", "Artist", 0, alternate.path()).text == "alternate");
    CHECK(Lyrics::current("Wide", "Artist", 0).text == QStringLiteral("中文"));
    return 0;
}
