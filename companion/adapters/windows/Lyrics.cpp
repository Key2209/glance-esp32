#include "Lyrics.h"

#include <QDateTime>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QMap>
#include <QMutex>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>
#include <windows.h>

namespace glance {
namespace {

QString normalized(const QString &value)
{
    return value.normalized(QString::NormalizationForm_KC).remove(QChar(0x200b)).remove(QChar(0xfeff))
        .replace(QChar(0x2019), QLatin1Char('\'')).simplified().toCaseFolded();
}

}

LyricIdentity LyricIdentity::from(const QString &title, const QString &artist)
{
    static const QRegularExpression soundtrack(QStringLiteral(
        R"(\s*(?:[-–—]\s*)?[(【\[][^)】\]]*《[^》]+》[^)】\]]*(?:主题曲|片头曲|片尾曲|插曲|推广曲|宣传曲|印象曲|ost)[)】\]]$)"));
    static const QRegularExpression guest(QStringLiteral(R"(\s*[(\[]\s*(?:feat|ft|featuring)\.?\s+([^)\]]+)[)\]]$)"));
    static const QRegularExpression split(QStringLiteral(R"(\s*[/、,;&|]\s*|\s+(?:feat|ft|featuring)\.?\s+)"));
    static const QRegularExpression spacing(QStringLiteral(R"(\s*[\[(【]\s*([^\])】]+?)\s*[\])】])"));
    static const QRegularExpression alias(QStringLiteral(R"((\p{Han})\s*\([a-z][a-z .'-]*\)$)"));
    QString name = normalized(title).remove(soundtrack);
    QString credits = normalized(artist);
    const auto featured = guest.match(name);
    if (featured.hasMatch()) {
        name.truncate(featured.capturedStart());
        if (!credits.isEmpty()) credits += '/' + featured.captured(1);
    }
    name.replace(spacing, QStringLiteral("(\\1)"));
    QStringList singers;
    for (auto singer : credits.split(split, Qt::SkipEmptyParts)) {
        singer.replace(alias, QStringLiteral("\\1"));
        if (!singers.contains(singer)) singers.append(singer);
    }
    singers.sort();
    return {name, singers};
}

namespace {

QString decode(const QByteArray &bytes)
{
    if (bytes.startsWith("\xff\xfe") || bytes.startsWith("\xfe\xff")) {
        const bool little = bytes.startsWith("\xff\xfe");
        if (bytes.size() % 2) return {};
        QString text;
        for (int index = 2; index < bytes.size(); index += 2) {
            const auto high = uchar(bytes.at(index + (little ? 1 : 0)));
            const auto low = uchar(bytes.at(index + (little ? 0 : 1)));
            text.append(QChar((high << 8) | low));
        }
        return text;
    }
    const auto utf8 = QString::fromUtf8(bytes);
    if (!utf8.contains(QChar::ReplacementCharacter)) return utf8;
    const int length = MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), nullptr, 0);
    if (!length) return {};
    std::wstring text(size_t(length), L'\0');
    if (!MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), text.data(), length))
        return {};
    return QString::fromStdWString(text);
}

int milliseconds(const QRegularExpressionMatch &stamp)
{
    const int seconds = stamp.captured(1).toInt() * 60 + stamp.captured(2).toInt();
    return seconds * 1000 + stamp.captured(3).leftJustified(3, '0').toInt();
}

LyricCue parseCue(const QString &raw, int startMs)
{
    static const QRegularExpression wordTime(QStringLiteral(R"(<(\d{1,3}):([0-5]\d)(?:[.:](\d{1,3}))?>)"));
    LyricCue cue;
    auto stamps = wordTime.globalMatch(raw);
    int end = 0, count = 0;
    while (stamps.hasNext()) {
        const auto stamp = stamps.next();
        const auto segment = raw.mid(end, stamp.capturedStart() - end);
        cue.text += segment;
        count += int(segment.toUcs4().size());
        cue.anchors.insert(count, milliseconds(stamp) - startMs);
        end = int(stamp.capturedEnd());
    }
    cue.text += raw.mid(end);
    int spaces = 0;
    while (spaces < cue.text.size() && cue.text.at(spaces).isSpace()) ++spaces;
    cue.text = cue.text.trimmed();
    if (spaces && !cue.anchors.isEmpty()) {
        QMap<int, int> adjusted;
        for (auto it = cue.anchors.cbegin(); it != cue.anchors.cend(); ++it)
            adjusted.insert(qMax(0, it.key() - spaces), it.value());
        cue.anchors = adjusted;
    }
    return cue;
}

LyricTimeline parseLines(const QString &text, const QString &title, const QString &artist, bool hasArtist)
{
    static const QRegularExpression metadata(QStringLiteral(R"(^\[(ti|ar|offset):([^\]]*)\])"),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression timestamp(QStringLiteral(R"(\G\[(\d{1,3}):([0-5]\d)(?:[.:](\d{1,3}))?\])"));
    QString taggedArtist, taggedTitle;
    int offset = 0;
    LyricTimeline lines;
    QString contents = text;
    contents.replace("\r\n", "\n").replace('\r', '\n');
    for (const auto &raw : contents.split('\n')) {
        const auto line = raw.trimmed();
        const auto tag = metadata.match(line);
        if (tag.hasMatch()) {
            const auto key = tag.captured(1).toLower();
            if (key == "ar") taggedArtist = normalized(tag.captured(2));
            if (key == "ti") taggedTitle = normalized(tag.captured(2));
            if (key == "offset") offset = tag.captured(2).toInt();
            continue;
        }
        QList<int> times;
        int end = 0;
        while (true) {
            const auto stamp = timestamp.match(line, end);
            if (!stamp.hasMatch()) break;
            times.append(milliseconds(stamp));
            end = int(stamp.capturedEnd());
        }
        if (times.isEmpty()) continue;
        const auto lyric = parseCue(line.mid(end), times.first());
        for (const int time : times) {
            if (!lines.contains(time) || lines.value(time).text.isEmpty()) lines.insert(time, lyric);
        }
    }
    if (!title.isEmpty()) {
        if (!hasArtist && taggedArtist.isEmpty()) return {};
        const auto declared = LyricIdentity::from(taggedTitle.isEmpty() ? title : taggedTitle,
                                                  taggedArtist.isEmpty() ? artist : taggedArtist);
        if (!(declared == LyricIdentity::from(title, artist))) return {};
    }
    if (std::none_of(lines.cbegin(), lines.cend(), [](const LyricCue &cue) { return !cue.text.isEmpty(); }))
        return {};
    if (!offset) return lines;
    LyricTimeline adjusted;
    for (auto line = lines.cbegin(); line != lines.cend(); ++line)
        adjusted.insert(line.key() - offset, line.value());
    return adjusted;
}

void addTiming(LyricLine &line, const LyricCue &cue, qint64 start, qint64 end, int positionMs)
{
    if (line.text.isEmpty()) return;
    const int count = int(line.text.toUcs4().size());
    const auto terminal = cue.anchors.lowerBound(count);
    if (terminal != cue.anchors.cend() && terminal.value() > 0 &&
        (end <= start || start + terminal.value() < end))
        end = start + terminal.value();
    const auto first = qMax(qint64(0), start);
    if (end <= first || end > 65535000 || end < positionMs || end - first > 65535) return;
    line.startMs = int(first);
    line.endMs = int(end);
    int index = 0;
    qint64 time = start;
    const auto fill = [&](int limit, qint64 until) {
        const int begin = index;
        for (; index < limit && index < 384; ++index) {
            const auto at = time + (until - time) * (index - begin) / (limit - begin);
            line.offsets.append(quint16(qMax(qint64(0), at - first)));
        }
        time = until;
    };
    for (auto anchor = cue.anchors.cbegin(); anchor != terminal && index < 384; ++anchor) {
        const auto at = start + anchor.value();
        if (at >= time && at < end) fill(anchor.key(), at);
    }
    fill(count, end);
}

struct Cache {
    QString root;
    QString title;
    QString artist;
    QFileInfo file;
    QElapsedTimer scanned;
    LyricTimeline lines;

    void find()
    {
        scanned.start();
        file = {};
        lines.clear();
        const QString artistFirst = artist + " - " + title;
        const QString titleFirst = title + " - " + artist;
        const auto wanted = LyricIdentity::from(title, artist);
        static const QRegularExpression suffix(QStringLiteral(R"(_(?:h|hq|sq|lq)$)"));
        static const QRegularExpression separator(QStringLiteral(R"(\s*[-–—]\s*)"));
        QDirIterator files(root, {"*.lrc"}, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            files.next();
            const auto info = files.fileInfo();
            auto name = normalized(info.completeBaseName());
            if (name != title && name != artistFirst && name != titleFirst) name.remove(suffix);
            bool hasArtist = name == artistFirst || name == titleFirst;
            auto cuts = separator.globalMatch(name);
            while (!hasArtist && cuts.hasNext()) {
                const auto cut = cuts.next();
                const auto first = name.left(cut.capturedStart());
                const auto last = name.mid(cut.capturedEnd());
                hasArtist = LyricIdentity::from(first, last) == wanted || LyricIdentity::from(last, first) == wanted;
            }
            if (!hasArtist && !(LyricIdentity::from(name, artist) == wanted)) continue;
            constexpr int maxBytes = 512 * 1024;
            QFile input(info.filePath());
            if (info.size() > maxBytes || !input.open(QIODevice::ReadOnly)) continue;
            const auto data = input.read(maxBytes + 1);
            if (data.size() > maxBytes) continue;
            lines = parseLines(decode(data), title, artist, hasArtist);
            if (!lines.isEmpty()) {
                file = info;
                break;
            }
        }
    }
};

}

LyricLine Lyrics::current(const QString &title, const QString &artist, int positionSeconds,
                          const QString &rootOverride)
{
    if (positionSeconds < 0 || positionSeconds > 86400) return {};
    return localAt(title, artist, positionSeconds * 1000, rootOverride);
}

LyricLine Lyrics::localAt(const QString &title, const QString &artist, int positionMs,
                          const QString &rootOverride, int durationMs)
{
    if (positionMs < 0) return {};
    return at(localTimeline(title, artist, rootOverride), positionMs, QStringLiteral("本地 LRC"), durationMs);
}

LyricTimeline Lyrics::localTimeline(const QString &title, const QString &artist, const QString &rootOverride)
{
    const auto song = normalized(title);
    const auto singer = normalized(artist);
    if (song.isEmpty() || singer.isEmpty()) return {};
    const auto root = rootOverride.isEmpty()
        ? qEnvironmentVariable("GLANCE_LYRICS_DIR", QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
        : rootOverride;
    if (root.isEmpty()) return {};
    static QMutex mutex;
    static Cache cache;
    QMutexLocker lock(&mutex);
    if (cache.root != root || cache.title != song || cache.artist != singer) {
        cache.root = root;
        cache.title = song;
        cache.artist = singer;
        cache.find();
    } else if (cache.lines.isEmpty()) {
        if (cache.scanned.elapsed() >= 15000) cache.find();
    } else {
        const QFileInfo current(cache.file.filePath());
        if (current.lastModified() != cache.file.lastModified() || current.size() != cache.file.size())
            cache.find();
    }
    return cache.lines;
}

LyricTimeline Lyrics::timeline(const QString &text)
{
    if (text.isEmpty() || text.size() > 512 * 1024 || text.contains(QChar::Null) ||
        text.contains(QChar::ReplacementCharacter)) return {};
    return parseLines(text.startsWith(QChar(0xfeff)) ? text.mid(1) : text, {}, {}, true);
}

LyricLine Lyrics::at(const LyricTimeline &lines, int positionMs, const QString &source, int durationMs)
{
    if (positionMs < 0 || lines.isEmpty()) return {};
    LyricLine result;
    result.source = source;
    const auto next = lines.upperBound(positionMs);
    if (next != lines.cend()) {
        result.nextMs = next.key();
        result.next = next->text;
    }
    if (next == lines.cbegin()) return result;
    const auto current = std::prev(next);
    result.text = current->text;
    if (current != lines.cbegin()) result.previous = std::prev(current)->text;
    addTiming(result, current.value(), current.key(), result.nextMs >= 0 ? result.nextMs : durationMs, positionMs);
    return result;
}

LyricLine Lyrics::timedText(const QString &text, int positionMs)
{
    return at(timeline(text), positionMs, QStringLiteral("QQMusicMonitor"));
}

void CurrentLyricFile::setPath(const QString &path)
{
    if (path == path_) return;
    *this = {};
    path_ = path;
}

LyricLine CurrentLyricFile::current(const QString &track, bool playing)
{
    if (path_.isEmpty()) return {};
    const bool switched = observed_ && track_ != track;
    observed_ = true;
    track_ = track;
    if (switched || track.isEmpty()) accepted_ = false;
    const QFileInfo info(path_);
    constexpr int maximumBytes = 4096;
    QFile input(path_);
    if (!info.isFile() || info.isSymLink() || info.size() > maximumBytes ||
        !input.open(QIODevice::ReadOnly)) return {};
    const auto bytes = input.read(maximumBytes + 1);
    if (bytes.size() != info.size() || input.error() != QFile::NoError) return {};
    const auto stamp = info.lastModified();
    const auto age = stamp.msecsTo(QDateTime::currentDateTime());
    if (stamp != modified_ || bytes != bytes_) {
        accepted_ = !track.isEmpty() && stamp.isValid() && age >= -2000 &&
                    (switched ? bytes != bytes_ && age <= 2000 : age <= 15000);
        bytes_ = bytes;
        modified_ = stamp;
    }
    if (playing && age > 30000) accepted_ = false;
    if (!accepted_) return {};
    const bool wide = bytes.startsWith("\xff\xfe") || bytes.startsWith("\xfe\xff");
    if (wide && bytes.size() % 2) return {};
    auto text = wide ? decode(bytes) : QString::fromUtf8(bytes.constData(), int(bytes.size()));
    if (text.contains(QChar::ReplacementCharacter) || text.contains(QChar::Null) || !text.isValidUtf16())
        return {};
    text = text.trimmed();
    if (text.contains('\n') || text.contains('\r')) return {};
    return {text, QStringLiteral("实时歌词文件")};
}

}
