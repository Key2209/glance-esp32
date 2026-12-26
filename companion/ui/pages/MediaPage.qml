import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import "../components"

Item {
    id: page
    property bool fullscreen
    property bool lyricsMode: false
    property bool controlsHidden: false
    readonly property bool immersive: fullscreen && lyricsMode
    property real chrome: controlsHidden ? 0 : 1
    Behavior on chrome { NumberAnimation { duration: 320; easing.type: Easing.InOutCubic } }
    signal toggleFullscreen()
    signal manageDevice()
    readonly property bool active: visible && Window.window && Window.window.visible
                                   && Window.window.visibility !== Window.Minimized
    readonly property bool liveTrack: liveMode && companion.hasPlayer
    readonly property bool canControl: companion.hasPlayer && (liveMode ? !companion.busy : companion.authorized)
    readonly property bool hasTiming: liveTrack && companion.duration > 0
    readonly property bool hasAudio: liveMode && companion.volume <= 100
    readonly property color base: liveTrack ? companion.musicBase : liveMode ? "#273b52" : "#58374f"
    readonly property color accent: liveTrack ? companion.musicAccent : liveMode ? "#a4e6d6" : "#ffd7aa"

    function reveal() {
        controlsHidden = false
        if (immersive && active) idle.restart()
        else idle.stop()
    }
    onImmersiveChanged: reveal()
    onActiveChanged: reveal()
    HoverHandler {
        property point last: Qt.point(-1, -1)
        enabled: page.immersive
        cursorShape: page.controlsHidden ? Qt.BlankCursor : Qt.ArrowCursor
        onPointChanged: {
            if (point.position.x === last.x && point.position.y === last.y) return
            last = point.position
            page.reveal()
        }
    }
    TapHandler {
        enabled: page.immersive
        onPressedChanged: page.reveal()
    }
    Timer {
        id: idle
        interval: 3300
        onTriggered: {
            if (timeline.pressed || volume.pressed) restart()
            else page.controlsHidden = page.immersive && page.active
        }
    }

    function timestamp(total) {
        const seconds = total % 60
        return Math.floor(total / 60) + ":" + (seconds < 10 ? "0" : "") + seconds
    }
    function lyricFallback() {
        if (!companion.hasPlayer) return lyricsMode ? "等待媒体播放" : ""
        if (!liveMode) return lyricsMode ? "模拟播放暂无歌词" : ""
        if (companion.lyricSource) return "等待下一句歌词"
        if (companion.playerName === "QQ 音乐") {
            if (companion.onlineLyrics && companion.lyricStatus) return companion.lyricStatus
            if (companion.lyricFile) return "等待实时歌词文件更新"
            if (companion.monitorEnabled) return companion.monitorConnected
                    ? "等待匹配当前曲目的歌词" : "等待本机 QQMusicMonitor 连接"
        }
        return lyricsMode ? "暂无歌词，可在设置中选择 LRC 目录" : ""
    }

    Rectangle {
        id: stage
        anchors.fill: parent
        color: page.immersive ? "#020408" : Qt.darker(page.base, 1.35)
        MusicLight {
            anchors.fill: parent
            visible: !page.immersive
            base: page.base
            accent: page.accent
        }

        readonly property real gutter: Math.round(Math.min(96, width * 0.047))
        readonly property real inset: Math.round(Math.min(44, height * 0.035))
        readonly property real available: Math.max(0, width - 2 * gutter)
        readonly property real coverSide: Math.round(Math.min(available * 0.455, height * 0.668, 740))
        readonly property real topEdge: Math.round((height - coverSide) / 2)
        readonly property real split: Math.round(gutter + coverSide + available * 0.074)
        readonly property real columnWidth: Math.max(0, width - gutter - split)
        readonly property int playSize: Math.round(Math.max(52, Math.min(86, coverSide * 0.183)))
        readonly property bool compact: height < 570 || width < 740

        Row {
            id: status
            visible: !page.lyricsMode
            x: stage.gutter
            y: stage.inset + (44 - height) / 2
            spacing: 10
            Row {
                anchors.verticalCenter: parent.verticalCenter
                height: 18
                spacing: 3
                Repeater {
                    model: 4
                    delegate: Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        radius: 1.5
                        height: [8, 16, 12, 7][index]
                        color: page.accent
                        SequentialAnimation on scale {
                            running: page.active && status.visible && companion.playing
                            loops: Animation.Infinite
                            NumberAnimation { to: 0.42; duration: 230 + index * 70; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1; duration: 350 - index * 35; easing.type: Easing.InOutSine }
                        }
                    }
                }
            }
            Text {
                text: !companion.hasPlayer ? "等待播放" : (companion.playing ? "正在播放" : "已暂停")
                      + (liveMode ? "  ·  " + companion.playerName : "")
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: "#e6ffffff"
            }
        }
        Row {
            id: modes
            opacity: page.chrome
            enabled: !page.controlsHidden
            x: stage.width - stage.gutter - width + 9
            y: stage.inset
            spacing: 6
            MusicButton {
                symbol: page.lyricsMode ? "album" : "lyrics"
                text: page.lyricsMode ? "封面视图" : "歌词视图"
                onClicked: page.lyricsMode = !page.lyricsMode
            }
            MusicButton {
                symbol: page.fullscreen ? "collapse" : "expand"
                text: page.fullscreen ? "退出全屏 (Esc)" : "全屏 (F11)"
                onClicked: page.toggleFullscreen()
            }
        }

        MusicArtwork {
            id: art
            opacity: page.chrome
            x: stage.gutter
            y: page.lyricsMode ? stage.inset : stage.topEdge
            width: page.lyricsMode ? (stage.compact ? 46 : 58) : stage.coverSide
            height: width
            source: page.liveTrack ? companion.coverUrl : ""
            playing: companion.playing
            miniature: page.lyricsMode
        }
        Column {
            id: info
            opacity: page.chrome
            x: page.lyricsMode ? art.x + art.width + 16 : stage.split
            y: page.lyricsMode ? art.y + (art.height - height) / 2 : stage.topEdge - 4
            width: page.lyricsMode ? Math.max(0, modes.x - x - 14) : stage.columnWidth
            spacing: page.lyricsMode ? 2 : 5
            Text {
                width: parent.width
                text: companion.hasPlayer ? companion.trackTitle : "暂无曲目"
                textFormat: Text.PlainText
                font.pixelSize: page.lyricsMode ? 18 : Math.max(24, Math.min(64, Math.round(stage.coverSide * 0.111)))
                font.weight: Font.Bold
                minimumPixelSize: page.lyricsMode ? 16 : Math.min(26, font.pixelSize)
                fontSizeMode: Text.HorizontalFit
                elide: Text.ElideRight
                color: "white"
            }
            Text {
                width: parent.width
                text: !companion.hasPlayer ? (liveMode ? "在播放器中选择一首歌" : "在设置中打开模拟播放器")
                      : page.liveTrack ? [companion.artist, companion.album].filter(function(item) {
                            return item && item !== companion.trackTitle
                        }).join("  ·  ") : companion.artist
                textFormat: Text.PlainText
                font.pixelSize: page.lyricsMode ? 14 : Math.max(16, Math.min(28, Math.round(stage.coverSide * 0.055)))
                elide: Text.ElideRight
                color: "#c7ffffff"
            }
        }

        Connections {
            target: liveMode ? companion : null
            enabled: lyrics.pulseEnabled
            function onMusicPulse(strength) { lyrics.emphasize(strength) }
        }
        MusicLyrics {
            id: lyrics
            x: immersive ? 0 : page.lyricsMode ? (stage.width - width) / 2 : stage.split
            y: immersive ? 0 : page.lyricsMode ? art.y + art.height + 8 : info.y + info.height + 6
            width: immersive ? stage.width : page.lyricsMode ? Math.min(1350, stage.available) : stage.columnWidth
            height: immersive ? stage.height : Math.max(0, transport.y - y - 6)
            immersive: page.immersive
            seeking: timeline.pressed || timeline.pending || timeline.holding || timeline.waiting
            insetTop: art.y + art.height + 8
            insetBottom: stage.height - transport.y + 6
            title: companion.hasPlayer ? companion.trackTitle : ""
            albumTint: page.base
            focused: page.lyricsMode
            active: page.active
            playing: companion.playing
            accent: page.accent
            line: page.liveTrack ? companion.lyric : ""
            previousLine: page.liveTrack ? companion.previousLyric : ""
            nextLine: page.liveTrack ? companion.nextLyric : ""
            sampleMs: page.liveTrack ? companion.positionMs : 0
            startMs: page.liveTrack ? companion.lyricStartMs : 0
            endMs: page.liveTrack ? companion.lyricEndMs : 0
            offsets: page.liveTrack ? companion.lyricOffsets : []
            fallback: page.lyricFallback()
        }

        Item {
            id: transport
            opacity: page.chrome
            enabled: !page.controlsHidden
            x: page.lyricsMode ? (stage.width - width) / 2 : stage.split
            y: (page.lyricsMode ? footer.y - 12 : stage.topEdge + stage.coverSide) - height
            width: page.lyricsMode ? Math.min(stage.available * 0.86, 840) : stage.columnWidth
            height: stage.playSize + (page.hasTiming ? (stage.compact ? 55 : 68) : 0)
            MediaSlider {
                id: timeline
                width: parent.width + 14
                x: -7
                visible: page.hasTiming
                enabled: page.hasTiming && companion.canSeek && (!companion.busy || companion.seekBusy)
                subtle: true
                waiting: liveMode && companion.seekBusy
                trackKey: page.liveTrack ? companion.trackTitle + "\n" + companion.artist : ""
                to: page.hasTiming ? companion.duration : 1
                observed: page.hasTiming ? Math.min(companion.position, companion.duration) : 0
                trackColor: "#3fffffff"
                fillColor: "white"
                knobBorder: "white"
                Accessible.name: "播放进度"
                onSubmitted: function(target) { companion.seek(target) }
            }
            Text {
                y: 28
                visible: page.hasTiming
                text: page.timestamp(Math.round(timeline.value))
                font.pixelSize: 13
                color: "#c7ffffff"
            }
            Text {
                y: 28
                anchors.right: parent.right
                visible: page.hasTiming
                text: page.hasTiming ? "−" + page.timestamp(Math.max(0, companion.duration - Math.round(timeline.value))) : ""
                font.pixelSize: 13
                color: "#c7ffffff"
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                spacing: Math.max(18, parent.width * 0.072)
                MusicButton {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "上一曲"
                    symbol: "previous"
                    glyphSize: Math.round(stage.playSize * 0.4)
                    enabled: page.canControl && (!liveMode || companion.canPrevious)
                    onClicked: companion.previous()
                }
                MusicButton {
                    text: companion.playing ? "暂停" : "播放"
                    width: stage.playSize
                    symbol: companion.playing ? "pause" : "play"
                    glyphSize: Math.round(stage.playSize * 0.69)
                    enabled: page.canControl && (!liveMode || companion.canToggle)
                    onClicked: companion.togglePlayback()
                }
                MusicButton {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "下一曲"
                    symbol: "next"
                    glyphSize: Math.round(stage.playSize * 0.4)
                    enabled: page.canControl && (!liveMode || companion.canNext)
                    onClicked: companion.next()
                }
            }
        }

        Item {
            id: footer
            opacity: page.chrome
            enabled: !page.controlsHidden
            x: stage.gutter
            y: stage.height - height - stage.inset
            width: stage.available
            height: 44
            Row {
                id: audio
                visible: liveMode
                anchors.right: parent.right
                height: parent.height
                spacing: 8
                MusicButton {
                    symbol: liveMode && companion.muted ? "muted" : "volume"
                    text: liveMode && companion.muted ? "取消静音" : "静音"
                    enabled: page.hasAudio && !companion.busy
                    onClicked: companion.setMuted(!companion.muted)
                }
                MediaSlider {
                    id: volume
                    subtle: true
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(210, stage.width * 0.18)
                    enabled: page.hasAudio && !companion.busy
                    to: 100
                    observed: page.hasAudio ? companion.volume : 0
                    trackColor: "#3fffffff"
                    fillColor: "#deffffff"
                    knobBorder: "white"
                    Accessible.name: "系统音量"
                    onSubmitted: function(target) { companion.setVolume(target) }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 48
                    horizontalAlignment: Text.AlignRight
                    text: !page.hasAudio ? "不可用" : companion.muted && !volume.pressed
                          ? "已静音" : Math.round(volume.value) + "%"
                    color: "#c7ffffff"
                    font.pixelSize: 13
                }
            }
            Row {
                width: Math.max(0, parent.width - (audio.visible ? audio.width + 16 : 0))
                height: parent.height
                spacing: 12
                Button {
                    id: manage
                    visible: !companion.authorized
                    height: parent.height
                    padding: 0
                    text: "管理设备"
                    onClicked: page.manageDevice()
                    background: Item {}
                    contentItem: Text {
                        text: manage.text
                        color: page.accent
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        font.underline: manage.hovered || manage.visualFocus
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - (manage.visible ? manage.width + 12 : 0))
                    text: {
                        if (companion.mediaFeedback) return companion.mediaFeedback
                        if (!companion.authorized) return liveMode ? "连接 Glance P4 后自动同步" : "连接已授权的终端后可模拟播放"
                        if (!liveMode) return companion.hasPlayer ? "模拟播放" : ""
                        return page.liveTrack && companion.lyricSource ? "歌词  ·  " + companion.lyricSource : ""
                    }
                    color: "#acffffff"
                    font.pixelSize: 13
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
            }
        }
    }
    onLyricsModeChanged: enter.restart()
    onVisibleChanged: if (visible) enter.restart()
    NumberAnimation {
        id: enter
        target: stage
        property: "opacity"
        from: 0.78
        to: 1
        duration: 200
        easing.type: Easing.OutCubic
    }
}
