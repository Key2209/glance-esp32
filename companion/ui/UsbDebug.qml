import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "components"

ApplicationWindow {
    visible: true
    width: 880
    height: 590
    minimumWidth: 760
    minimumHeight: 560
    title: "余光 · Glance USB 联调"
    color: GlanceTheme.background
    font.pixelSize: 14
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 18
        RowLayout {
            Layout.fillWidth: true
            Column {
                spacing: 6
                Label {
                    text: "Glance P4  /  电脑状态"
                    color: GlanceTheme.text
                    font.pixelSize: 24
                    font.bold: true
                }
                Label {
                    text: "Windows   →   " + (companion.host || "Linux") + "   →   USB Serial/JTAG"
                    color: GlanceTheme.muted
                }
            }
            Item { Layout.fillWidth: true }
            StatusPill {
                label: companion.status
                tone: companion.fresh ? GlanceTheme.success : GlanceTheme.warning
                fill: companion.fresh ? GlanceTheme.successSoft : GlanceTheme.warningSoft
            }
        }
        RowLayout {
            spacing: 16
            Layout.fillWidth: true
            MetricCard {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                expanded: true
                title: "CPU 使用率"
                history: companion.cpuHistory
            }
            MetricCard {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                expanded: true
                title: "内存占用"
                history: companion.memoryHistory
                accent: GlanceTheme.success
            }
        }
        Card {
            Layout.fillWidth: true
            implicitHeight: 64
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 12
                Label {
                    Layout.fillWidth: true
                    text: companion.music
                    color: GlanceTheme.text
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Label {
                    text: companion.musicStatus
                    color: GlanceTheme.muted
                }
            }
        }
        RowLayout {
            Column {
                spacing: 5
                Label {
                    text: "已确认 " + companion.confirmed + " 帧     ·     最近往返 " +
                          (companion.confirmed ? companion.latency + " ms" : "—")
                    color: GlanceTheme.text
                    font.weight: Font.DemiBold
                }
                Label {
                    text: "每秒发送一次，图表仅显示开发板已回传的读数。"
                    color: GlanceTheme.muted
                }
            }
            Item { Layout.fillWidth: true }
            AppButton {
                text: companion.sampling ? "停止发送" : "重新连接"
                primary: !companion.sampling
                onClicked: companion.sampling ? companion.stop() : companion.start()
            }
        }
    }
}
