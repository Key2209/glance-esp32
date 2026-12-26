#pragma once

#include <QString>

namespace glance {

struct AudioState {
    int volume = 101;
    bool muted = false;
};

class SystemAudio {
public:
    static AudioState read();
    static QString execute(const QString &verb, int value);
};

}
