import QtQuick 2.15
import QtQuick.Controls 2.15

Slider {
    id: slider
    property int observed: 0
    property bool pending: false
    property bool holding: false
    property color trackColor: GlanceTheme.subtle
    property color fillColor: GlanceTheme.accent
    property color knobBorder: GlanceTheme.surface
    property bool subtle: false
    property bool waiting: false
    property string trackKey
    signal submitted(int target)
    from: 0
    stepSize: 1
    snapMode: Slider.SnapAlways
    hoverEnabled: true
    implicitHeight: 30
    padding: 0
    opacity: enabled ? 1 : 0.5

    Binding {
        target: slider
        property: "value"
        value: slider.observed
        when: !slider.pressed && !slider.pending && !slider.holding
        restoreMode: Binding.RestoreNone
    }
    onObservedChanged: {
        if (!waiting && Math.abs(observed - value) <= 1) {
            settle.stop()
            holding = false
        }
    }
    onTrackKeyChanged: {
        commit.stop()
        settle.stop()
        pending = false
        holding = false
    }
    onWaitingChanged: {
        if (waiting) settle.stop()
        else if (holding) settle.restart()
    }
    onMoved: {
        pending = true
        if (!pressed) commit.restart()
    }
    onPressedChanged: {
        if (pressed) commit.stop()
        else if (pending) commit.restart()
    }
    Timer {
        id: commit
        interval: 35
        onTriggered: {
            const target = Math.round(slider.value)
            slider.holding = slider.enabled
            if (slider.enabled && !slider.waiting) settle.restart()
            slider.pending = false
            if (slider.enabled) slider.submitted(target)
        }
    }
    Timer {
        id: settle
        interval: 1600
        onTriggered: slider.holding = false
    }

    background: Rectangle {
        x: slider.handle.width / 2
        y: Math.round((slider.height - height) / 2)
        width: slider.width - slider.handle.width
        height: slider.pressed ? 9 : slider.hovered ? 7 : 5
        radius: height / 2
        color: slider.trackColor
        Behavior on height { NumberAnimation { duration: 100 } }
        Rectangle {
            width: parent.width * slider.visualPosition
            height: parent.height
            radius: parent.radius
            color: slider.fillColor
        }
    }
    handle: Rectangle {
        x: slider.visualPosition * (slider.width - width)
        y: (slider.height - height) / 2
        implicitWidth: 14
        implicitHeight: 14
        radius: 7
        color: slider.fillColor
        border.width: 2
        border.color: slider.knobBorder
        scale: slider.pressed ? 1.35 : slider.hovered || slider.visualFocus ? 1.05 : slider.subtle ? 0 : 1
        Behavior on scale { NumberAnimation { duration: 100 } }
    }
}
