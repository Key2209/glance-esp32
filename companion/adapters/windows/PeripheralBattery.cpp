#include "PeripheralBattery.h"
#include "KeyboardBattery.h"
#include "RazerBattery.h"
#include <windows.h>
#include <setupapi.h>
#include <initguid.h>
#include <devguid.h>
#include <devpkey.h>
#include <QHash>
#include <QUuid>

namespace glance {
namespace {

constexpr DEVPROPKEY batteryKey = {{0x104ea319, 0x6ee2, 0x4701, {0xbd, 0x47, 0x8d, 0xdb, 0xf4, 0x25, 0xbb, 0xe5}}, 2};
constexpr DEVPROPKEY connectedKey = {{0x83da6326, 0x97a6, 0x4088, {0x94, 0x53, 0xa1, 0x92, 0x3f, 0x57, 0x3b, 0x29}}, 15};

template<typename Value>
bool property(HDEVINFO devices, SP_DEVINFO_DATA &node, const DEVPROPKEY &key, DEVPROPTYPE type, Value &value)
{
    DEVPROPTYPE actual = 0;
    DWORD size = 0;
    return SetupDiGetDevicePropertyW(devices, &node, &key, &actual, reinterpret_cast<PBYTE>(&value),
                                     sizeof value, &size, 0) && actual == type && size == sizeof value;
}

QString friendlyName(HDEVINFO devices, SP_DEVINFO_DATA &node)
{
    wchar_t name[256]{};
    DEVPROPTYPE type = 0;
    if (!SetupDiGetDevicePropertyW(devices, &node, &DEVPKEY_Device_FriendlyName, &type,
                                    reinterpret_cast<PBYTE>(name), sizeof name, nullptr, 0) ||
        type != DEVPROP_TYPE_STRING) return {};
    name[255] = 0;
    return QString::fromWCharArray(name).simplified().left(80);
}

void readBluetooth(PeripheralBattery &sample)
{
    struct Input { bool mouse = false, keyboard = false; };
    QHash<QUuid, Input> inputs;
    for (const auto *kind : {&GUID_DEVCLASS_MOUSE, &GUID_DEVCLASS_KEYBOARD, &GUID_DEVCLASS_BLUETOOTH}) {
        auto devices = SetupDiGetClassDevsW(kind, nullptr, nullptr, DIGCF_PRESENT);
        if (devices == INVALID_HANDLE_VALUE) continue;
        SP_DEVINFO_DATA node{};
        node.cbSize = sizeof node;
        for (DWORD index = 0; SetupDiEnumDeviceInfo(devices, index, &node); ++index) {
            GUID id{};
            if (!property(devices, node, DEVPKEY_Device_ContainerId, DEVPROP_TYPE_GUID, id) ||
                QUuid(id).isNull()) continue;
            if (kind == &GUID_DEVCLASS_MOUSE) inputs[QUuid(id)].mouse = true;
            else if (kind == &GUID_DEVCLASS_KEYBOARD) inputs[QUuid(id)].keyboard = true;
            else {
                const auto input = inputs.value(QUuid(id));
                DEVPROP_BOOLEAN connected = DEVPROP_FALSE;
                BYTE level = 0;
                if ((!input.mouse && !input.keyboard) ||
                    !property(devices, node, connectedKey, DEVPROP_TYPE_BOOLEAN, connected) ||
                    !property(devices, node, batteryKey, DEVPROP_TYPE_BYTE, level)) continue;
                sample.considerBluetooth(connected == DEVPROP_TRUE, input.mouse, input.keyboard,
                                          {int(level), friendlyName(devices, node)});
            }
        }
        SetupDiDestroyDeviceInfoList(devices);
    }
}

}

void PeripheralBattery::considerBluetooth(bool connected, bool isMouse, bool isKeyboard, const BatteryReading &reading)
{
    if (!connected || !reading.valid() || (!isMouse && !isKeyboard)) return;
    if (isMouse && isKeyboard) {
        isMouse = reading.name.contains(QStringLiteral("mouse"), Qt::CaseInsensitive) ||
                  reading.name.contains(QStringLiteral("鼠标"));
        isKeyboard = reading.name.contains(QStringLiteral("keyboard"), Qt::CaseInsensitive) ||
                     reading.name.contains(QStringLiteral("键盘"));
        if (isMouse == isKeyboard) return;
    }
    auto &target = isMouse ? mouse : keyboard;
    if (!target.valid()) target = reading;
}

QByteArray PeripheralBattery::frame(const QByteArray &prefix) const
{
    return "GL1 BAT " + prefix + ' ' + QByteArray::number(mouse.wireValue()) + ' ' +
           QByteArray::number(keyboard.wireValue()) + '\n';
}

PeripheralBattery PeripheralBattery::read()
{
    PeripheralBattery sample;
    bool mouseDetected = false, keyboardDetected = false;
    const int mouseLevel = razerMouseBattery(&mouseDetected);
    const int keyboardLevel = receiverKeyboardBattery(&keyboardDetected);
    if (mouseDetected) sample.mouse = {mouseLevel, QStringLiteral("Razer DeathAdder V3 Pro")};
    if (keyboardDetected) sample.keyboard = {keyboardLevel, QStringLiteral("AULA F87ProV2C")};
    if (!sample.mouse.valid() || !sample.keyboard.valid()) readBluetooth(sample);
    return sample;
}

}
