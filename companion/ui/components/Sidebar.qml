import QtQuick 2.15
import QtQuick.Controls 2.15

Rectangle {
    id: sidebar
    property int currentIndex
    signal selected(int index)
    color: GlanceTheme.surface

    Rectangle {
        anchors.right: parent.right
        height: parent.height
        width: 1
        color: GlanceTheme.border
    }
    Row {
        x: 24
        y: 29
        spacing: 12
        Rectangle {
            width: 42
            height: 42
            radius: 13
            color: "#5967dc"
            Glyph { anchors.centerIn: parent; width: 30; height: 30; name: "glance"; ink: "white" }
        }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            Label { text: "Glance"; color: GlanceTheme.text; font.pixelSize: 20; font.weight: Font.Bold }
            Label { text: "余光 · 桌面伴侣"; color: GlanceTheme.muted; font.pixelSize: 11 }
        }
    }

    Column {
        y: 116
        width: parent.width - 30
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 6
        Repeater {
            model: ["概览", "设备", "电脑", "媒体", "设置"]
            delegate: ItemDelegate {
                id: nav
                width: parent.width
                height: 46
                text: modelData
                highlighted: sidebar.currentIndex === index
                hoverEnabled: true
                onClicked: sidebar.selected(index)
                background: Rectangle {
                    radius: 12
                    color: nav.highlighted ? GlanceTheme.accentSoft
                           : nav.hovered ? GlanceTheme.background : "transparent"
                    border.color: nav.visualFocus ? GlanceTheme.accent : "transparent"
                    Behavior on color { ColorAnimation { duration: 120 } }
                }
                contentItem: Item {
                    Row {
                        x: 8
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 14
                        Glyph {
                            name: ["grid", "device", "computer", "music", "settings"][index]
                            ink: nav.highlighted ? GlanceTheme.accent : GlanceTheme.muted
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            text: nav.text
                            color: nav.highlighted ? GlanceTheme.accent : GlanceTheme.text
                            font.pixelSize: 15
                            font.weight: nav.highlighted ? Font.DemiBold : Font.Normal
                        }
                    }
                }
            }
        }
    }

    Column {
        x: 24
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 28
        spacing: 10
        AppButton {
            visible: liveMode
            text: "收起到托盘"
            onClicked: companion.hideToTray()
        }
        StatusPill {
            visible: !liveMode
            label: "模拟模式"
            tone: GlanceTheme.warning
            fill: GlanceTheme.warningSoft
        }
        Label {
            text: liveMode ? (companion.sampling ? "USB 自动连接已开启" : "USB 自动连接已暂停")
                           : "未接入真实设备"
            color: GlanceTheme.muted
            font.pixelSize: 12
        }
    }
}
