#pragma once

#include <QString>
#include <QStringList>
#include <QDateTime>
#include <QMap>
#include <QVector>

namespace glance {

struct LyricIdentity {
    QString title;
    QStringList singers;
    bool operator==(const LyricIdentity &other) const { return title == other.title && singers == other.singers; }
    static LyricIdentity from(const QString &title, const QString &artist);
};

struct LyricCue {
    QString text;
    QMap<int, int> anchors;
    bool operator==(const LyricCue &other) const { return text == other.text && anchors == other.anchors; }
};
using LyricTimeline = QMap<qint64, LyricCue>;

struct LyricLine {
    QString text;
    QString source;
    qint64 nextMs = -1;
    QString previous, next;
    int startMs = 0, endMs = 0;
    QVector<quint16> offsets;
};

class Lyrics {
public:
    static LyricLine current(const QString &title, const QString &artist, int positionSeconds,
                             const QString &rootOverride = {});
    static LyricLine localAt(const QString &title, const QString &artist, int positionMs, const QString &root,
                             int durationMs = 0);
    static LyricTimeline localTimeline(const QString &title, const QString &artist, const QString &root);
    static LyricTimeline timeline(const QString &text);
    static LyricLine at(const LyricTimeline &lines, int positionMs, const QString &source, int durationMs = 0);
    static LyricLine timedText(const QString &text, int positionMs);
};

class CurrentLyricFile {
public:
    void setPath(const QString &path);
    QString path() const { return path_; }
    LyricLine current(const QString &track, bool playing);
private:
    QString path_, track_;
    QDateTime modified_;
    QByteArray bytes_;
    bool accepted_ = false, observed_ = false;
};

}
