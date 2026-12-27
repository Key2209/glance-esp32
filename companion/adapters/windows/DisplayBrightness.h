#pragma once

#include <QString>

namespace glance {

struct DisplayState {
    int brightness = 101;
    QString name;
    QString id;
};

class DisplayBrightness {
public:
    static DisplayState read();
    static QString execute(int value, const DisplayState &expected);
};

}
