#pragma once

#include <QRect>
#include <QString>

namespace glance {

struct QqMusic {
    QString title;
    QString artist;
    int position = 0;
    int duration = 0;
    bool playing = false;
    bool playbackKnown = false;
    quintptr playerWindow = 0;
    QRect seekBounds = {};
    static QqMusic current();
};

}
