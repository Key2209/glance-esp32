#pragma once

#include <QString>

namespace glance {

class LyricOutput {
public:
    QString path() const;
    bool publish(const QString &line, const QString &inputPath = {});
};

}
