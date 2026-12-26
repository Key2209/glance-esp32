import QtQuick 2.15
import QtQuick.Controls 2.15
import "../components"

PageBody {
    Card {
        width: parent.width
        implicitHeight: 130
        Column {
            x: 24; y: 22
            spacing: 16
            Label { text: "外观"; color: GlanceTheme.text; font.pixelSize: 17; font.weight: Font.DemiBold }
            Row {
                spacing: 10
                Repeater {
                    model: ["跟随系统", "浅色", "深色"]
                    delegate: AppButton {
                        text: modelData
                        primary: appearance.mode === index
                        onClicked: appearance.mode = index
                    }
                }
            }
        }
    }
    Card {
        visible: liveMode
        width: parent.width
        implicitHeight: startup.implicitHeight + 36
        ToggleRow {
            id: startup
            x: 24; y: 18
            width: parent.width - 48
            title: "登录 Windows 后在托盘启动"
            subtitle: !liveMode ? "" : !companion.directUsb ? "此选项只用于 USB 直连。"
                      : companion.startupError || "登录后自动等待 USB 连接。双击托盘图标可打开主窗口。"
            enabled: liveMode && companion.directUsb
            checked: liveMode && companion.launchAtLogin
            onToggled: function(value) { companion.launchAtLogin = value }
        }
    }
    Card {
        visible: liveMode
        width: parent.width
        implicitHeight: lyrics.implicitHeight + 44
        Column {
            id: lyrics
            x: 24
            y: 22
            width: parent.width - 48
            spacing: 14
            Label { text: "歌词同步"; color: GlanceTheme.text; font.pixelSize: 17; font.weight: Font.DemiBold }
            ToggleRow {
                width: parent.width
                title: "优先跟随 QQ 音乐"
                subtitle: "QQ 音乐有曲目时，播放控制和歌词都跟随它。关闭后跟随 Windows 当前播放器。"
                checked: liveMode && companion.preferQQ
                onToggled: function(value) { companion.preferQQ = value }
            }
            ToggleRow {
                width: parent.width
                title: "在线匹配 QQ 音乐歌词"
                subtitle: "没有本地歌词时，用歌名和歌手向 QQ 音乐查询同步歌词。无需开启桌面歌词。"
                checked: liveMode && companion.onlineLyrics
                onToggled: function(value) { companion.onlineLyrics = value }
            }
            Label {
                width: parent.width
                text: "优先读取本地 LRC 文字歌词。文件名可使用“歌手 - 歌名.lrc”，支持子目录。"
                color: GlanceTheme.muted
                wrapMode: Text.Wrap
            }
            Row {
                width: parent.width
                spacing: 16
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - directory.width - parent.spacing
                    text: liveMode ? (companion.lyricsFolder || "Windows 音乐库") : ""
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: GlanceTheme.text
                }
                AppButton {
                    id: directory
                    text: "选择目录"
                    onClicked: companion.chooseLyricsFolder()
                }
            }
            Rectangle { width: parent.width; height: 1; color: GlanceTheme.border }
            AppButton {
                id: extraLyrics
                checkable: true
                text: checked ? "收起外部歌词来源" : "其他歌词来源"
            }
            ToggleRow {
                visible: extraLyrics.checked
                width: parent.width
                title: "QQMusicMonitor"
                subtitle: !liveMode || !companion.monitorEnabled ? "没有本地 LRC 时，从本机读取与 QQ 音乐曲目匹配的歌词。"
                          : companion.monitorConnected ? "已连接。按当前播放时间同步一句歌词。"
                          : "等待本机 QQMusicMonitor 启动并开启服务。"
                checked: liveMode && companion.monitorEnabled
                onToggled: function(value) { companion.monitorEnabled = value }
            }
            Label {
                visible: extraLyrics.checked
                width: parent.width
                text: "也可以选择实时更新的 current_lyric.txt。仅在 QQ 音乐播放时使用。"
                color: GlanceTheme.muted
                wrapMode: Text.Wrap
            }
            Row {
                visible: extraLyrics.checked
                width: parent.width
                spacing: 12
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - selectFile.width - parent.spacing
                                    - (clearFile.visible ? clearFile.width + parent.spacing : 0))
                    text: liveMode ? (companion.lyricFile || "未选择实时歌词文件") : ""
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: GlanceTheme.text
                }
                AppButton {
                    id: clearFile
                    visible: liveMode && companion.lyricFile.length > 0
                    text: "取消使用"
                    onClicked: companion.clearLyricFile()
                }
                AppButton {
                    id: selectFile
                    text: "选择文件"
                    onClicked: companion.chooseLyricFile()
                }
            }
            Rectangle { width: parent.width; height: 1; color: GlanceTheme.border }
            Label {
                width: parent.width
                text: !liveMode ? "" : (companion.lyricWritten ? "当前一句已同步到 " : "无法写入 ") + companion.lyricOutput
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                color: GlanceTheme.muted
            }
        }
    }
    Card {
        visible: !liveMode
        width: parent.width
        implicitHeight: options.implicitHeight + 44
        Column {
            id: options
            x: 24; y: 22
            width: parent.width - 48
            spacing: 14
            Label { text: "模拟环境"; color: GlanceTheme.text; font.pixelSize: 17; font.weight: Font.DemiBold }
            ToggleRow {
                width: parent.width
                title: "模拟播放器"
                subtitle: "关闭后，概览和媒体页将显示无播放器状态。"
                checked: !liveMode && demo.playerOpen
                onToggled: function(value) { demo.playerOpen = value }
            }
            Rectangle { width: parent.width; height: 1; color: GlanceTheme.border }
            ToggleRow {
                width: parent.width
                title: "模拟会话校验失败"
                subtitle: "下次配对或重新连接时生效，不影响当前会话。"
                checked: !liveMode && demo.rejectSession
                onToggled: function(value) { demo.rejectSession = value }
            }
        }
    }
}
