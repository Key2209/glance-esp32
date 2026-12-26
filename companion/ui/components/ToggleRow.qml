import QtQuick 2.15
import QtQuick.Controls 2.15

Item {
    id: row
    property string title
    property string subtitle
    property alias checked: toggle.checked
    signal toggled(bool value)
    implicitHeight: Math.max(labels.implicitHeight + 12, 62)

    Column {
        id: labels
        anchors.left: parent.left
        anchors.right: toggle.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 5
        Label { text: row.title; color: GlanceTheme.text; font.weight: Font.DemiBold }
        Label {
            width: parent.width
            text: row.subtitle
            color: GlanceTheme.muted
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }
    }
    Switch {
        id: toggle
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        Accessible.name: row.title
        onToggled: row.toggled(checked)
        indicator: Rectangle {
            x: toggle.leftPadding
            y: (toggle.height - height) / 2
            implicitWidth: 44
            implicitHeight: 26
            radius: 13
            color: toggle.checked ? "#5967dc" : GlanceTheme.muted
            border.color: toggle.visualFocus ? GlanceTheme.accent : "transparent"
            Behavior on color { ColorAnimation { duration: 130 } }
            Rectangle {
                x: toggle.checked ? 21 : 3
                y: 3
                width: 20; height: 20; radius: 10
                color: "white"
                Behavior on x { NumberAnimation { duration: 130; easing.type: Easing.OutQuad } }
            }
        }
    }
}
