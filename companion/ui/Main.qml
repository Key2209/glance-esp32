import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15
import "components"
import "pages"

ApplicationWindow {
    id: window
    visible: !startInTray
    width: 1120
    height: 760
    minimumWidth: 900
    minimumHeight: 620
    title: "余光 · Glance Companion"
    color: GlanceTheme.background
    font.pixelSize: 14

    property int pageIndex: 0
    readonly property bool musicPage: pageIndex === 3
    property bool restoreMaximized: false
    readonly property bool musicFullscreen: pageIndex === 3 && visibility === Window.FullScreen
    readonly property var titles: ["概览", liveMode ? "USB 设备" : "设备与配对", "电脑状态", "媒体控制", "设置"]
    readonly property bool connecting: liveMode ? companion.sampling : companion.verifying || companion.pairing

    function toggleMusicFullscreen() {
        if (musicFullscreen) {
            if (restoreMaximized) showMaximized()
            else showNormal()
        } else {
            restoreMaximized = visibility === Window.Maximized
            showFullScreen()
        }
    }

    Shortcut {
        sequence: "F11"
        enabled: window.pageIndex === 3
        onActivated: window.toggleMusicFullscreen()
    }
    Shortcut {
        sequence: "Escape"
        enabled: window.musicFullscreen
        onActivated: window.toggleMusicFullscreen()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Sidebar {
            visible: !window.musicFullscreen
            Layout.fillHeight: true
            Layout.preferredWidth: window.width < 1020 ? 184 : 212
            currentIndex: window.pageIndex
            onSelected: function(index) { window.pageIndex = index }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            Layout.leftMargin: window.musicPage ? 0 : 32
            Layout.rightMargin: window.musicPage ? 0 : 20
            Layout.topMargin: window.musicPage ? 0 : 26
            Layout.bottomMargin: window.musicPage ? 0 : 14
            spacing: 20

            RowLayout {
                visible: !window.musicPage
                Layout.fillWidth: true
                Layout.rightMargin: 12
                Label {
                    Layout.fillWidth: true
                    text: window.titles[window.pageIndex]
                    color: GlanceTheme.text
                    font.pixelSize: 28
                    font.weight: Font.Bold
                }
                PeripheralBattery {
                    compact: true
                    visible: window.pageIndex === 0 && available
                    Layout.rightMargin: 14
                    onShowDetails: window.pageIndex = 2
                }
                PeripheralBattery {
                    compact: true
                    keyboard: true
                    visible: window.pageIndex === 0 && available
                    Layout.rightMargin: 14
                    onShowDetails: window.pageIndex = 2
                }
                StatusPill {
                    label: companion.connectionText
                    tone: companion.authorized ? GlanceTheme.success
                          : window.connecting ? GlanceTheme.accent : GlanceTheme.muted
                    fill: companion.authorized ? GlanceTheme.successSoft
                          : window.connecting ? GlanceTheme.accentSoft : GlanceTheme.surface
                }
            }

            StackLayout {
                id: pages
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 0
                Layout.minimumHeight: 0
                currentIndex: window.pageIndex

                OverviewPage { onManageDevice: window.pageIndex = 1 }
                DevicesPage { onRequestRevoke: revokeDialog.open() }
                ComputerPage {}
                MediaPage {
                    fullscreen: window.musicFullscreen
                    onToggleFullscreen: window.toggleMusicFullscreen()
                    onManageDevice: {
                        if (window.musicFullscreen) window.toggleMusicFullscreen()
                        window.pageIndex = 1
                    }
                }
                SettingsPage {}
            }
        }
    }

    ConfirmPopup {
        visible: !liveMode && companion.pairing
        heading: "允许 Glance P4 配对？"
        explanation: liveMode ? "" : "确认后，模拟终端通过会话校验即可查看 CPU 和内存使用率，并控制媒体播放。\n\n还剩 "
                     + companion.secondsLeft + " 秒，超时将自动拒绝。"
        cancelText: "拒绝"
        confirmText: "允许配对"
        onCancelled: companion.decidePairing(false)
        onConfirmed: companion.decidePairing(true)
    }

    ConfirmPopup {
        id: revokeDialog
        destructive: true
        heading: "撤销对 Glance P4 的信任？"
        explanation: "立即断开会话，停止共享指标和媒体控制。下次连接时需要重新配对。"
        cancelText: "取消"
        confirmText: "撤销信任"
        onCancelled: close()
        onConfirmed: {
            companion.revoke()
            close()
        }
    }
}
