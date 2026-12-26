import QtQuick 2.15
import QtQuick.Controls 2.15

Card {
    id: card
    property bool manage: false
    signal manageDevice()
    signal requestRevoke()
    implicitHeight: Math.max(210, details.implicitHeight + 48)
    color: GlanceTheme.dark ? "#20273f" : "#e9edff"
    border.color: GlanceTheme.dark ? "#323c5b" : "#dfe5fb"

    Column {
        id: details
        anchors.left: parent.left
        anchors.leftMargin: 26
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - preview.width - 86
        spacing: 12
        Label {
            text: "Glance P4"
            color: GlanceTheme.text
            font.pixelSize: 24
            font.weight: Font.Bold
        }
        Label {
            width: parent.width
            text: companion.connectionHint
            textFormat: Text.PlainText
            color: GlanceTheme.dark ? "#c1cae2" : "#515f80"
            wrapMode: Text.Wrap
            lineHeight: 1.2
        }
        Row {
            spacing: 10
            topPadding: 6
            AppButton {
                primary: !companion.authorized || !card.manage
                enabled: liveMode || (!companion.verifying && !companion.pairing)
                text: {
                    if (liveMode) {
                        if (!card.manage) return "管理设备"
                        return companion.sampling ? "立即重连" : "开启自动连接"
                    }
                    if (companion.verifying) return "校验中…"
                    if (companion.pairing) return "等待确认"
                    if (companion.authorized) return card.manage ? "断开连接" : "管理设备"
                    return companion.trusted ? "重新连接" : "模拟配对"
                }
                onClicked: {
                    if (liveMode) {
                        if (!card.manage) card.manageDevice()
                        else if (companion.sampling) companion.reconnect()
                        else companion.start()
                    } else if (companion.authorized) {
                        if (card.manage) companion.disconnectDevice()
                        else card.manageDevice()
                    } else if (companion.trusted) {
                        companion.reconnect()
                    } else {
                        companion.requestPairing()
                    }
                }
            }
            AppButton {
                visible: card.manage && (liveMode ? companion.sampling : companion.trusted)
                destructive: true
                text: liveMode ? "断开并暂停" : "撤销信任"
                onClicked: liveMode ? companion.stop() : card.requestRevoke()
            }
        }
    }

    // A static illustration, not a screen capture or a simulated clock.
    Item {
        id: preview
        width: Math.min(244, card.width * 0.30)
        height: width * 0.64
        anchors.right: parent.right
        anchors.rightMargin: 40
        anchors.verticalCenter: parent.verticalCenter
        Rectangle {
            x: 6; y: 11
            width: parent.width - 12; height: parent.height
            radius: 18
            color: "#185362b3"
        }
        Rectangle {
            anchors.fill: parent
            radius: 16
            color: "#212841"
            border.width: 2
            border.color: "#454f6b"
            Landscape {
                anchors.fill: parent
                anchors.margins: 9
                cornerRadius: 8
            }
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 3
                anchors.horizontalCenter: parent.horizontalCenter
                width: 10; height: 3; radius: 1.5
                color: companion.authorized ? "#61efba" : "#748095"
                Behavior on color { ColorAnimation { duration: 180 } }
            }
        }
    }
}
