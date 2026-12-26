#pragma once

#include <QString>

namespace glance {

class MediaControl {
public:
    static QString execute(const QString &verb, int value, const QString &title, const QString &artist,
                           bool wasPlaying, int duration);
};

}
