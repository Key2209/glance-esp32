import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Card {
    id: player
    property bool expanded: false
    readonly property bool fullPlayer: liveMode && expanded
    readonly property bool audioAvailable: liveMode && companion.volume <= 100
    implicitHeight: fullPlayer ? 256 : expanded ? 232 : 124
    readonly property bool canControl: companion.hasPlayer && (liveMode ? !companion.busy : companion.authorized)

    function timestamp(total) {
        const minutes = Math.floor(total / 60)
        const seconds = total % 60
        return minutes + ":" + (seconds < 10 ? "0" : "") + seconds
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 22
        anchors.bottomMargin: player.fullPlayer ? 78 : 22
        spacing: 20
        Item {
            Layout.preferredWidth: player.expanded ? (player.width >= 760 ? 152 : 104) : 78
            Layout.preferredHeight: Layout.preferredWidth
            opacity: companion.hasPlayer ? 1 : 0.35
            Landscape { anchors.fill: parent; sunset: true; visible: art.status !== Image.Ready }
            Image {
                id: art
                anchors.fill: parent
                source: liveMode && companion.hasPlayer ? companion.coverUrl : ""
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                cache: false
                smooth: true
            }
        }
        Column {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: player.expanded ? 5 : 4
            Label {
                text: !companion.hasPlayer ? "媒体" : (companion.playing ? "正在播放" : "已暂停")
                      + (liveMode ? "  ·  " + companion.playerName : "")
                color: GlanceTheme.accent
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
            Label {
                width: parent.width
                text: companion.hasPlayer ? companion.trackTitle : "暂无播放器"
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: player.expanded ? 22 : 18
                font.weight: Font.Bold
                color: GlanceTheme.text
            }
            Label {
                width: parent.width
                text: companion.hasPlayer ? (liveMode ? [companion.artist, companion.album].filter(function(item) { return item }).join("  ·  ") : companion.artist)
                      : liveMode ? "在播放器中选择一首歌" : "在设置中打开模拟播放器"
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: GlanceTheme.muted
                font.pixelSize: 13
            }
            MediaSlider {
                id: timeline
                visible: player.fullPlayer && companion.hasPlayer && companion.duration > 0
                width: parent.width
                enabled: liveMode && companion.canSeek && (!companion.busy || companion.seekBusy)
                to: liveMode ? Math.max(1, companion.duration) : 1
                observed: liveMode ? companion.position : 0
                Accessible.name: "播放进度"
                onSubmitted: function(target) { companion.seek(target) }
            }
            Label {
                visible: timeline.visible
                text: liveMode ? player.timestamp(Math.round(timeline.value)) + "  /  " + player.timestamp(companion.duration) : ""
                color: GlanceTheme.muted
                font.pixelSize: 12
            }
        }
        Row {
            spacing: 10
            enabled: player.canControl
            AppButton {
                symbol: "previous"
                enabled: !liveMode || companion.canPrevious
                Accessible.name: "上一曲"
                onClicked: companion.previous()
            }
            AppButton {
                primary: true
                symbol: companion.playing ? "pause" : "play"
                enabled: !liveMode || companion.canToggle
                Accessible.name: companion.playing ? "暂停" : "播放"
                onClicked: companion.togglePlayback()
            }
            AppButton {
                symbol: "next"
                enabled: !liveMode || companion.canNext
                Accessible.name: "下一曲"
                onClicked: companion.next()
            }
        }
    }
    Rectangle {
        visible: player.fullPlayer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 22
        anchors.bottomMargin: 64
        height: 1
        color: GlanceTheme.border
    }
    RowLayout {
        visible: player.fullPlayer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 22
        anchors.bottomMargin: 13
        spacing: 14
        Label {
            Layout.fillWidth: true
            text: "系统音量"
            font.weight: Font.DemiBold
            color: GlanceTheme.text
        }
        AppButton {
            enabled: player.audioAvailable && !companion.busy
            symbol: liveMode && companion.muted ? "muted" : "volume"
            Accessible.name: liveMode && companion.muted ? "取消静音" : "静音"
            onClicked: companion.setMuted(!companion.muted)
        }
        MediaSlider {
            id: volumeSlider
            Layout.preferredWidth: Math.min(300, player.width * 0.36)
            enabled: player.audioAvailable && !companion.busy
            to: 100
            observed: player.audioAvailable ? companion.volume : 0
            Accessible.name: "系统音量"
            onSubmitted: function(target) { companion.setVolume(target) }
        }
        Label {
            Layout.preferredWidth: 60
            horizontalAlignment: Text.AlignRight
            color: GlanceTheme.muted
            text: !player.audioAvailable ? "不可用" : companion.muted && !volumeSlider.pressed
                  ? "已静音" : Math.round(volumeSlider.value) + "%"
        }
    }
}
