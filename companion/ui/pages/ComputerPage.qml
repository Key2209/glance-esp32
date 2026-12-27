import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "../components"

PageBody {
    id: page
    objectName: "computerPage"
    readonly property var desktop: liveMode ? companion.desktop : null
    property bool controls: false
    readonly property bool busy: liveMode && companion.busy
    onControlsChanged: contentY = 0
    onVisibleChanged: if (!visible) controls = false

    function speed(bytes) {
        if (bytes < 0 || !isFinite(bytes)) return "—"
        const units = ["B/s", "KB/s", "MB/s", "GB/s"]
        let unit = 0
        while (bytes >= 1024 && unit < units.length - 1) {
            bytes /= 1024
            unit++
        }
        return bytes.toFixed(unit && bytes < 100 ? 1 : 0) + " " + units[unit]
    }

    RowLayout {
        visible: liveMode
        width: parent.width
        spacing: 10
        AppButton {
            text: "运行状态"
            primary: !page.controls
            onClicked: page.controls = false
        }
        AppButton {
            text: "电脑控制"
            primary: page.controls
            onClicked: page.controls = true
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            horizontalAlignment: Text.AlignRight
            text: page.controls && page.desktop ? page.desktop.feedback : ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: GlanceTheme.muted
        }
    }

    Row {
        visible: !page.controls
        width: parent.width
        spacing: 18
        MetricCard {
            width: (parent.width - parent.spacing) / 2
            height: page.height > 590 ? 220 : 172
            title: "CPU 使用率"
            history: companion.cpuHistory
        }
        MetricCard {
            width: (parent.width - parent.spacing) / 2
            height: page.height > 590 ? 220 : 172
            title: "内存占用"
            history: companion.memoryHistory
            accent: GlanceTheme.success
        }
    }
    Card {
        visible: !page.controls && liveMode
        width: parent.width
        implicitHeight: 86
        Row {
            anchors.fill: parent
            Repeater {
                model: ["下载", "上传", "GPU 温度", "GPU 风扇"]
                delegate: Item {
                    width: parent.width / 4
                    height: parent.height
                    Rectangle {
                        visible: index > 0
                        anchors.verticalCenter: parent.verticalCenter
                        width: 1; height: 40
                        color: GlanceTheme.border
                    }
                    Column {
                        x: 22
                        width: parent.width - 32
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Label {
                            text: modelData
                            font.pixelSize: 13
                            color: GlanceTheme.muted
                        }
                        Label {
                            width: parent.width
                            text: !page.desktop ? "—"
                                  : index === 0 ? page.speed(page.desktop.down)
                                  : index === 1 ? page.speed(page.desktop.up)
                                  : index === 2 ? (page.desktop.gpu < 0 ? "—" : page.desktop.gpu + " °C")
                                  : page.desktop.fan < 0 ? "—" : page.desktop.fan + " RPM"
                            font.pixelSize: page.width < 720 ? 18 : 21
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                            color: GlanceTheme.text
                        }
                    }
                }
            }
        }
    }
    Card {
        visible: !page.controls
        width: parent.width
        implicitHeight: details.implicitHeight + 32
        Column {
            id: details
            width: parent.width - 48
            x: 24; y: 16
            spacing: 10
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
            RowLayout {
                width: parent.width
                Label {
                    text: "性能采样　" + (companion.sampledAt || "—")
                          + (!companion.fresh && companion.cpuHistory.length ? " · 已过期" : "")
                    color: companion.fresh ? GlanceTheme.muted : GlanceTheme.warning
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    text: liveMode ? (!companion.sampling ? "USB 自动连接已暂停，可在设备页重新开启。"
                                    : companion.sharing ? "正在同步到 Glance P4" : "等待 Glance P4 连接")
                          : !companion.sampling ? "采样已暂停，指标共享已停止。"
                          : !companion.authorized ? "仅本机可见，终端尚未获得授权。"
                          : companion.sharing ? "当前会话可共享最新指标。" : "正在等待新样本。"
                    color: companion.sharing ? GlanceTheme.success : GlanceTheme.muted
                    elide: Text.ElideRight
                }
            }
        }
    }

    Card {
        visible: page.controls
        width: parent.width
        implicitHeight: mixer.implicitHeight + 36
        Column {
            id: mixer
            x: 22; y: 18
            width: parent.width - 44
            spacing: 12
            RowLayout {
                width: parent.width
                spacing: 16
                Label {
                    text: "音频输出"
                    color: GlanceTheme.text
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                ComboBox {
                    id: outputPicker
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: 38
                    model: page.desktop ? page.desktop.outputs : []
                    currentIndex: page.desktop ? page.desktop.output : -1
                    enabled: count > 0 && !page.busy
                    Accessible.name: "Windows 默认音频输出"
                    palette.text: GlanceTheme.text
                    palette.windowText: GlanceTheme.text
                    palette.buttonText: GlanceTheme.text
                    palette.button: GlanceTheme.subtle
                    palette.base: GlanceTheme.surface
                    palette.window: GlanceTheme.surface
                    palette.highlight: GlanceTheme.accentSoft
                    palette.highlightedText: GlanceTheme.accent
                    background: Rectangle {
                        radius: 10
                        color: GlanceTheme.subtle
                        border.color: outputPicker.visualFocus ? GlanceTheme.accent : "transparent"
                    }
                    contentItem: Label {
                        text: outputPicker.currentText || (outputPicker.count ? "选择输出设备" : "未找到输出设备")
                        textFormat: Text.PlainText
                        leftPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        color: outputPicker.enabled ? GlanceTheme.text : GlanceTheme.muted
                        elide: Text.ElideRight
                    }
                    onActivated: function(index) {
                        if (page.desktop && index !== page.desktop.output)
                            page.desktop.execute("OUTPUT", index)
                        currentIndex = Qt.binding(function() { return page.desktop ? page.desktop.output : -1 })
                    }
                }
            }
            Grid {
                id: sliderGrid
                width: parent.width
                columns: 2
                columnSpacing: 30
                rowSpacing: 8
                Repeater {
                    model: ["外接显示器", "QQ 音乐", "浏览器", "游戏"]
                    delegate: Column {
                        id: control
                        width: (sliderGrid.width - sliderGrid.columnSpacing) / 2
                        readonly property string verb: ["BRIGHT", "MUSICVOL", "WEBVOL", "GAMEVOL"][index]
                        readonly property int level: !page.desktop ? 101
                            : index === 0 ? page.desktop.brightness : index === 1 ? page.desktop.music
                            : index === 2 ? page.desktop.browser : page.desktop.game
                        readonly property bool available: level >= 0 && level <= 100
                        RowLayout {
                            width: parent.width
                            spacing: 8
                            Label {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                text: index === 0 && page.desktop && page.desktop.displayName
                                      ? "亮度  " + page.desktop.displayName : modelData
                                textFormat: Text.PlainText
                                color: GlanceTheme.text
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Label {
                                text: control.available ? Math.round(slider.value) + "%"
                                      : index === 0 ? "DDC/CI 不可用" : "暂无音频"
                                color: control.available ? GlanceTheme.accent : GlanceTheme.muted
                                font.pixelSize: 13
                            }
                        }
                        MediaSlider {
                            id: slider
                            width: parent.width
                            to: 100
                            observed: control.available ? control.level : 0
                            enabled: control.available && !page.busy
                            waiting: page.busy
                            trackKey: index === 0 && page.desktop ? page.desktop.displayName : control.verb
                            Accessible.name: index === 0 ? "外接显示器亮度" : modelData + "音量"
                            onSubmitted: function(target) { page.desktop.execute(control.verb, target) }
                        }
                    }
                }
            }
            Rectangle { width: parent.width; height: 1; color: GlanceTheme.border }
            RowLayout {
                width: parent.width
                spacing: 10
                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: page.desktop && page.desktop.games ? "游戏进程 · " + page.desktop.games
                          : "使用常见游戏进程，可自行指定"
                    textFormat: Text.PlainText
                    color: GlanceTheme.muted
                    elide: Text.ElideRight
                }
                AppButton {
                    text: "选择游戏"
                    enabled: !page.busy
                    onClicked: page.desktop.chooseGames()
                }
                AppButton {
                    visible: !!page.desktop && !!page.desktop.games
                    text: "恢复默认"
                    enabled: !page.busy
                    onClicked: page.desktop.clearGames()
                }
            }
        }
    }

    Card {
        visible: page.controls
        width: parent.width
        implicitHeight: sceneList.implicitHeight + 36
        Column {
            id: sceneList
            x: 22; y: 18
            width: parent.width - 44
            spacing: 10
            RowLayout {
                width: parent.width
                Label {
                    text: "桌面场景"
                    color: GlanceTheme.text
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                Label {
                    Layout.fillWidth: true
                    text: "可多选应用或 AutoHotkey 脚本"
                    horizontalAlignment: Text.AlignRight
                    color: GlanceTheme.muted
                    font.pixelSize: 13
                }
            }
            Repeater {
                model: ["工作", "专注"]
                delegate: RowLayout {
                    id: scene
                    readonly property string summary: page.desktop ? (page.desktop.scenes[index] || "") : ""
                    width: parent.width
                    spacing: 10
                    Label {
                        text: modelData
                        Layout.preferredWidth: 50
                        font.weight: Font.DemiBold
                        color: GlanceTheme.text
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: scene.summary || "尚未设置"
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: GlanceTheme.muted
                    }
                    AppButton {
                        visible: !!scene.summary
                        text: "清空"
                        Accessible.name: "清空" + modelData + "场景"
                        enabled: !page.busy
                        onClicked: page.desktop.clearScene(index)
                    }
                    AppButton {
                        text: scene.summary ? "更改" : "设置"
                        Accessible.name: "设置" + modelData + "场景"
                        enabled: !page.busy
                        onClicked: page.desktop.chooseScene(index)
                    }
                    AppButton {
                        text: "启动"
                        Accessible.name: "启动" + modelData + "场景"
                        enabled: !!scene.summary && !page.busy
                        primary: !!scene.summary
                        onClicked: page.desktop.execute("SCENE", index)
                    }
                }
            }
        }
    }
}
