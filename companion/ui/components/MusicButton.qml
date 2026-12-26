import QtQuick 2.15
import QtQuick.Controls 2.15

Button {
    id: control
    property string symbol
    property int glyphSize: 21
    property bool primary: false
    property color ink: "white"
    padding: 0
    hoverEnabled: true
    implicitWidth: 44
    implicitHeight: width
    opacity: enabled ? 1 : 0.35
    scale: down ? 0.9 : hovered ? 1.05 : 1
    Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
    Accessible.name: text
    ToolTip.visible: hovered && enabled
    ToolTip.delay: 550
    ToolTip.text: text

    background: Rectangle {
        radius: height / 2
        color: control.primary ? "#fafafa" : control.down ? "#40ffffff"
               : control.hovered || control.visualFocus ? "#26ffffff" : "transparent"
        border.width: control.visualFocus ? 2 : 0
        border.color: control.primary ? control.ink : "white"
        Behavior on color { ColorAnimation { duration: 120 } }
    }
    contentItem: Item {
        Glyph {
            id: glyph
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: name === "play" ? 1 : 0
            width: control.glyphSize
            height: width
            name: control.symbol
            ink: control.ink
            onNameChanged: if (visible) pop.restart()
            NumberAnimation {
                id: pop
                target: glyph
                property: "scale"
                from: 0.68
                to: 1
                duration: 180
                easing.type: Easing.OutCubic
            }
        }
    }
}
