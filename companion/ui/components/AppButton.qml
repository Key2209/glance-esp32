import QtQuick 2.15
import QtQuick.Controls 2.15

Button {
    id: button
    property bool primary: false
    property bool destructive: false
    property string symbol: ""
    readonly property color ink: destructive ? GlanceTheme.danger : primary ? "white" : GlanceTheme.text
    implicitWidth: Math.max(38, contents.implicitWidth + (text.length ? 32 : 16))
    implicitHeight: 38
    padding: 0
    hoverEnabled: true
    opacity: enabled ? 1 : 0.45
    scale: down ? 0.97 : 1
    Behavior on scale { NumberAnimation { duration: 80 } }

    background: Rectangle {
        radius: 11
        border.color: button.visualFocus ? GlanceTheme.accent : "transparent"
        border.width: 2
        color: {
            if (button.destructive)
                return button.hovered ? GlanceTheme.dangerHover : GlanceTheme.dangerSoft
            if (button.primary)
                return button.hovered ? "#4856c8" : "#5967dc"
            return button.hovered ? GlanceTheme.accentSoft : GlanceTheme.subtle
        }
        Behavior on color { ColorAnimation { duration: 110 } }
    }
    contentItem: Item {
        Row {
            id: contents
            anchors.centerIn: parent
            spacing: 7
            Glyph {
                visible: button.symbol.length > 0
                name: button.symbol
                ink: button.ink
                anchors.verticalCenter: parent.verticalCenter
            }
            Label {
                visible: text.length > 0
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                color: button.ink
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
        }
    }
}
