#pragma once

#include <QStringList>

namespace glance {

struct DesktopAudioState {
    int music = 101;
    int browser = 101;
    int game = 101;
    QStringList outputs;
    int output = -1;
};

class DesktopAudio {
public:
    static DesktopAudioState read(const QStringList &games);
    static QString execute(const QString &verb, int value, const QStringList &games,
                           const QStringList &expectedOutputs);
};

}
