import QtQuick 2.15
import QtQuick.Controls 2.15
import "../components"

PageBody {
    Row {
        width: parent.width
        spacing: 18
        MetricCard {
            width: (parent.width - parent.spacing) / 2
            expanded: true
            title: "CPU 使用率"
            history: companion.cpuHistory
        }
        MetricCard {
            width: (parent.width - parent.spacing) / 2
            expanded: true
            title: "内存占用"
            history: companion.memoryHistory
            accent: GlanceTheme.success
        }
    }
    Card {
        width: parent.width
        implicitHeight: details.implicitHeight + 40
        Column {
            id: details
            width: parent.width - 48
            x: 24; y: 20
            spacing: 14
            Item {
                visible: liveMode
                width: parent.width
                height: 38
                Label {
                    width: parent.width - refreshButton.width - 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: liveMode && (companion.mouseBattery < 0 || companion.keyboardBattery < 0)
                          ? "若无读数，请唤醒键鼠后刷新" : "键鼠电量每 30 秒自动更新"
                    color: GlanceTheme.muted
                    elide: Text.ElideRight
                }
                AppButton {
                    id: refreshButton
                    anchors.right: parent.right
                    enabled: liveMode && !companion.readingBatteries
                    text: liveMode && companion.readingBatteries ? "读取中…" : "刷新电量"
                    onClicked: companion.refreshBatteries()
                }
            }
            Row {
                width: parent.width
                spacing: 22
                PeripheralBattery { width: (parent.width - 2 * parent.spacing - 1) / 2 }
                Rectangle { width: 1; height: 36; anchors.verticalCenter: parent.verticalCenter; color: GlanceTheme.border }
                PeripheralBattery {
                    width: (parent.width - 2 * parent.spacing - 1) / 2
                    keyboard: true
                }
            }
            Rectangle { width: parent.width; height: 1; color: GlanceTheme.border }
            ToggleRow {
                visible: !liveMode
                width: parent.width
                title: "模拟采样"
                subtitle: "每秒更新一次，超过 5 秒未更新时标记为过期。"
                checked: companion.sampling
                onToggled: function(value) { companion.sampling = value }
            }
            Rectangle { visible: !liveMode; width: parent.width; height: 1; color: GlanceTheme.border }
            Label {
                text: "性能采样　" + (companion.sampledAt || "—")
                      + (!companion.fresh && companion.cpuHistory.length ? " · 已过期" : "")
                color: companion.fresh ? GlanceTheme.muted : GlanceTheme.warning
            }
            Label {
                text: liveMode ? (!companion.sampling ? "USB 自动连接已暂停，可在设备页重新开启。"
                                : companion.sharing ? "正在同步到 Glance P4" : "等待 Glance P4 连接")
                      : !companion.sampling ? "采样已暂停，指标共享已停止。"
                      : !companion.authorized ? "仅本机可见，终端尚未获得授权。"
                      : companion.sharing ? "当前会话可共享最新指标。" : "正在等待新样本。"
                color: companion.sharing ? GlanceTheme.success : GlanceTheme.muted
            }
        }
    }
}
