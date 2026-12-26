#pragma once

#include <QByteArray>
#include <QString>

namespace glance {

struct BatteryReading {
    int percent = -1;
    QString name;
    bool valid() const { return percent >= 0 && percent <= 100; }
    int wireValue() const { return valid() ? percent : 101; }
};

struct PeripheralBattery {
    BatteryReading mouse, keyboard;
    void considerBluetooth(bool connected, bool isMouse, bool isKeyboard, const BatteryReading &reading);
    QByteArray frame(const QByteArray &prefix) const;
    static PeripheralBattery read();
};

}
