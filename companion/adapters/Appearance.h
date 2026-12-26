#pragma once

#include <QObject>

namespace glance {

class Appearance final : public QObject {
    Q_OBJECT
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)

public:
    Appearance();
    int mode() const { return mode_; }
    void setMode(int mode);
    bool dark() const;

signals:
    void changed();

private:
    enum Mode { System, Light, Dark };
    int mode_ = System;
};

}
