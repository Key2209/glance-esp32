#pragma once

#include <QByteArray>
#include <QString>

namespace glance {

struct InkMask {
    int width = 0, height = 0, split = 0;
    QByteArray runs;
};

InkMask renderInk(const QString &text, bool title, const QString &family);

}
