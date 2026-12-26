#pragma once

#include "MockDesktop.h"

#include <QObject>

namespace glance {

class DemoOptions final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool playerOpen READ playerOpen WRITE setPlayerOpen NOTIFY playerOpenChanged)
    Q_PROPERTY(bool rejectSession READ rejectSession WRITE setRejectSession NOTIFY rejectSessionChanged)

public:
    explicit DemoOptions(MockDesktop &desktop) : desktop_(desktop) {}

    bool playerOpen() const { return desktop_.playerOpen; }
    bool rejectSession() const { return !desktop_.verificationAllowed; }

    void setPlayerOpen(bool open)
    {
        if (open == playerOpen())
            return;
        desktop_.playerOpen = open;
        emit playerOpenChanged();
    }

    void setRejectSession(bool reject)
    {
        if (reject == rejectSession())
            return;
        desktop_.verificationAllowed = !reject;
        emit rejectSessionChanged();
    }

signals:
    void playerOpenChanged();
    void rejectSessionChanged();

private:
    MockDesktop &desktop_;
};

}
