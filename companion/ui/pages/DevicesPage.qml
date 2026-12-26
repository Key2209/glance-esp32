import QtQuick 2.15
import QtQuick.Controls 2.15
import "../components"

PageBody {
    id: page
    signal requestRevoke()

    DeviceCard {
        width: parent.width
        manage: true
        onRequestRevoke: page.requestRevoke()
    }
    Card {
        width: parent.width
        implicitHeight: details.implicitHeight + 48
        Column {
            id: details
            x: 24; y: 24
            width: parent.width - 48
            spacing: 14
            Label {
                width: parent.width
                text: liveMode ? (companion.directUsb ? "USB 直连" : "通过虚拟机连接")
                      : companion.trusted ? "受信任的设备 · Glance P4" : "暂无受信任的设备"
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: GlanceTheme.text
                font.pixelSize: 17
                font.weight: Font.DemiBold
            }
            Label {
                width: parent.width
                text: liveMode ? companion.status
                      : companion.trusted ? "断开连接会保留信任记录，重连时仍需校验。模拟记录仅在本次运行期间有效。"
                                        : "点击上方“模拟配对”发起请求，在 30 秒内确认或拒绝。"
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: GlanceTheme.muted
            }
            Rectangle { width: parent.width; height: 1; color: GlanceTheme.border }
            Label {
                text: "电脑指标　" + (companion.sharing ? "允许共享" : "未共享")
                color: companion.sharing ? GlanceTheme.success : GlanceTheme.muted
            }
            Label {
                text: "媒体控制　" + (liveMode ? (!companion.authorized ? "设备未连接"
                                            : companion.hasPlayer ? "已接入 " + companion.playerName : "等待媒体播放")
                                      : companion.authorized ? "已授权" : "未授权")
                color: companion.authorized && (!liveMode || companion.hasPlayer) ? GlanceTheme.success : GlanceTheme.muted
            }
            AppButton {
                visible: liveMode && companion.directUsb && companion.trusted && !companion.sampling
                text: "忘记此设备"
                onClicked: companion.forgetDevice()
            }
        }
    }
}
