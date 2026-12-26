import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root
    property bool keyboard: false
    property bool compact: false
    readonly property string kind: keyboard ? "键盘" : "鼠标"
    readonly property int level: liveMode ? (keyboard ? companion.keyboardBattery : companion.mouseBattery)
                                         : (keyboard ? 18 : 76)
    readonly property string deviceName: liveMode ? (keyboard ? companion.keyboardBatteryName : companion.mouseBatteryName)
                                                 : "模拟" + kind
    readonly property bool available: level >= 0 && level <= 100
    readonly property color tone: !available ? GlanceTheme.muted
                                : level <= 10 ? GlanceTheme.danger
                                : level <= 20 ? GlanceTheme.warning : GlanceTheme.success
    readonly property string reading: available ? level + "%" : "暂无读数"
    signal showDetails()

    implicitWidth: compact ? contents.implicitWidth : 260
    implicitHeight: compact ? 30 : 48
    activeFocusOnTab: compact
    Accessible.role: compact ? Accessible.Button : Accessible.StaticText
    Accessible.name: kind + "电量 " + reading + " " + deviceName
    Accessible.onPressAction: if (compact) showDetails()
    Keys.onSpacePressed: if (compact) showDetails()
    Keys.onReturnPressed: if (compact) showDetails()

    Rectangle {
        anchors.fill: parent
        anchors.margins: -4
        radius: 8
        visible: root.compact
        color: hover.hovered ? GlanceTheme.surface : "transparent"
        border.color: root.activeFocus ? GlanceTheme.accent : "transparent"
        Behavior on color { ColorAnimation { duration: 110 } }
    }
    RowLayout {
        id: contents
        anchors.fill: parent
        spacing: root.compact ? 6 : 12
        Glyph {
            name: root.keyboard ? "keyboard" : "mouse"
            Layout.preferredWidth: root.compact ? 19 : 26
            Layout.preferredHeight: Layout.preferredWidth
            ink: GlanceTheme.text
        }
        Column {
            visible: !root.compact
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 3
            Label {
                text: root.kind + "电量"
                font.weight: Font.DemiBold
                color: GlanceTheme.text
            }
            Label {
                visible: text.length > 0
                width: parent.width
                text: root.deviceName
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 12
                color: GlanceTheme.muted
            }
        }
        Label {
            text: root.reading
            font.pixelSize: root.compact || !root.available ? 13 : 19
            font.weight: root.available ? Font.DemiBold : Font.Normal
            color: root.level <= 20 || !root.available ? root.tone : GlanceTheme.text
        }
        Item {
            visible: root.available
            Layout.preferredWidth: root.compact ? 24 : 32
            Layout.preferredHeight: root.compact ? 12 : 16
            Rectangle {
                width: parent.width - 3
                height: parent.height
                color: "transparent"
                radius: 3
                border.color: root.level <= 20 ? root.tone : GlanceTheme.muted
                Rectangle {
                    x: 2; y: 2
                    width: root.level > 0 ? Math.max(1, (parent.width - 4) * root.level / 100) : 0
                    height: parent.height - 4
                    radius: 1.5
                    color: root.tone
                    Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
                }
            }
            Rectangle {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 2; height: parent.height * 0.4; radius: 1
                color: root.level <= 20 ? root.tone : GlanceTheme.muted
            }
        }
    }
    HoverHandler {
        id: hover
        cursorShape: root.compact ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
    TapHandler {
        enabled: root.compact
        onTapped: root.showDetails()
    }
    ToolTip.visible: hover.hovered && (compact || deviceName.length > 0)
    ToolTip.delay: 450
    ToolTip.text: "<span>" + (deviceName || kind).replace(/&/g, "&amp;").replace(/</g, "&lt;")
                  + " · " + reading + "</span>"
}
