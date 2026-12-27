#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <optional>

namespace glance {

struct MediaKey {
    int request;
    QString verb;
    int value;

    static std::optional<MediaKey> parse(const QByteArray &line, const QByteArray &tag)
    {
        const auto parts = line.split(' ');
        if ((parts.size() != 5 && parts.size() != 6) ||
            parts[0] != "GL1" || parts[1] != "KEY" || parts[2] != tag || tag.isEmpty()) return {};
        const int request = parts[3].toInt();
        if (request < 1 || request > 999999999 || QByteArray::number(request) != parts[3]) return {};
        const auto &verb = parts[4];
        int value = -1;
        if (verb == "VOL" || verb == "MUTE" || verb == "SEEK" || verb == "BRIGHT" ||
            verb == "MUSICVOL" || verb == "WEBVOL" || verb == "GAMEVOL" || verb == "OUTPUT" || verb == "SCENE") {
            if (parts.size() != 6) return {};
            value = parts[5].toInt();
            const int maximum = verb == "SEEK" ? 86400 : verb == "OUTPUT" ? 7 :
                                verb == "MUTE" || verb == "SCENE" ? 1 : 100;
            if (value < 0 || value > maximum || QByteArray::number(value) != parts[5]) return {};
        } else if (parts.size() != 5 ||
                   (verb != "TOGGLE" && verb != "PREV" && verb != "NEXT" && verb != "STOP")) {
            return {};
        }
        return MediaKey{request, QString::fromLatin1(verb), value};
    }
};

}
