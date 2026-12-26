pragma ComponentBehavior: Bound
import QtQuick 2.15

Item {
    id: lyrics
    property bool focused
    property bool immersive: false
    property bool seeking: false
    property real insetTop: 0
    property real insetBottom: 0
    property string title
    property color albumTint
    property bool playing
    property bool active
    property color accent
    property string line
    property string previousLine
    property string nextLine
    property string fallback
    property int sampleMs
    property int startMs
    property int endMs
    property var offsets: []
    property real pulse: 0
    readonly property bool pulseEnabled: active && playing && focused && !immersive && !!line
    onPulseEnabledChanged: {
        if (!pulseEnabled) {
            bounce.stop()
            pulse = 0
        }
    }
    function emphasize(strength) {
        if (!pulseEnabled || strength <= 0) return
        const intensity = Math.min(1, strength / 255)
        const peak = intensity * (0.28 + 0.72 * intensity)
        if (peak <= pulse) return
        bounce.stop()
        attack.to = peak
        bounce.start()
    }
    SequentialAnimation {
        id: bounce
        NumberAnimation {
            id: attack
            target: lyrics
            property: "pulse"
            duration: 70
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: lyrics
            property: "pulse"
            to: 0
            duration: 350
            easing.type: Easing.OutBack
            easing.overshoot: 0.85
        }
    }
    readonly property var letters: Array.from(line)
    readonly property bool timed: !!line && endMs > startMs && offsets.length === letters.length
    readonly property int litCount: {
        if (!timed) return letters.length
        const elapsed = sampleMs + drift - startMs
        let low = 0, high = offsets.length
        while (low < high) {
            const mid = (low + high) >> 1
            if (offsets[mid] <= elapsed) low = mid + 1
            else high = mid
        }
        return low
    }
    property int drift: 0
    property double sampledAt: Date.now()
    readonly property int textSize: focused ? Math.round(Math.min(64, width / 17, height * 0.155))
                                         : Math.round(Math.min(34, width / 14, height * 0.32))
    readonly property int gap: Math.max(10, Math.min(40, height * 0.09))
    readonly property int segmentSize: Math.max(12, Math.floor(width / Math.max(14, textSize)) * 2 - 2)
    readonly property int segmentStart: timed && letters.length > segmentSize
                                        ? Math.floor(Math.max(0, litCount - 1) / segmentSize) * segmentSize : 0

    function resync() {
        sampledAt = Date.now()
        drift = 0
    }
    function escapeText(value) {
        return value.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }
    onPlayingChanged: resync()
    onSampleMsChanged: resync()
    onLineChanged: if (active && line && !immersive) rise.restart()
    onStartMsChanged: if (active && line && !immersive) rise.restart()

    Timer {
        interval: lyrics.immersive ? 16 : 40
        repeat: true
        running: lyrics.active && lyrics.playing && lyrics.timed
                 && (!lyrics.immersive ? lyrics.litCount < lyrics.letters.length :
                     !lyrics.seeking && lyrics.sampleMs + lyrics.drift < lyrics.endMs) && lyrics.drift < 1600
        onTriggered: lyrics.drift = Math.max(0, Math.min(1600, Date.now() - lyrics.sampledAt))
    }
    Item {
        id: verse
        visible: !lyrics.immersive
        anchors.fill: parent
        transform: Translate { id: floatOffset }
        ParallelAnimation {
            id: rise
            NumberAnimation {
                target: floatOffset
                property: "y"
                from: lyrics.focused ? 16 : 8
                to: 0
                duration: 290
                easing.type: Easing.OutCubic
            }
            NumberAnimation { target: verse; property: "opacity"; from: 0.55; to: 1; duration: 190 }
        }
        Text {
            width: parent.width
            anchors.bottom: current.top
            anchors.bottomMargin: lyrics.gap
            visible: lyrics.focused
            text: lyrics.previousLine
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Math.max(15, lyrics.textSize * 0.68)
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            textFormat: Text.PlainText
            color: "#87ffffff"
        }
        Text {
            id: current
            width: parent.width
            readonly property real scaleRoom: Math.max(0, Math.min(0.125,
                        width * 1.05 / Math.max(1, contentWidth) - 1,
                        lyrics.gap / Math.max(1, height)))
            scale: 1 + lyrics.pulse * scaleRoom
            transform: Translate { y: -lyrics.pulse * Math.min(8, lyrics.gap * 0.3) }
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: !lyrics.focused && following.visible ? -following.height / 2 - 5 : 0
            text: {
                if (!lyrics.line) return lyrics.escapeText(lyrics.fallback)
                if (!lyrics.timed) return lyrics.escapeText(lyrics.line)
                const end = lyrics.segmentStart + lyrics.segmentSize
                const head = lyrics.escapeText(lyrics.letters.slice(lyrics.segmentStart, lyrics.litCount).join(""))
                const tail = lyrics.escapeText(lyrics.letters.slice(lyrics.litCount, end).join(""))
                return (lyrics.segmentStart ? "…" : "") + '<font color="' + lyrics.accent + '">' + head
                       + '</font>' + tail + (end < lyrics.letters.length ? "…" : "")
            }
            textFormat: Text.StyledText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: lyrics.line ? (lyrics.timed ? "#b0ffffff" : lyrics.accent) : "#b4ffffff"
            font.weight: lyrics.line ? Font.Bold : Font.Normal
            font.pixelSize: lyrics.line ? Math.max(15, lyrics.textSize) : (lyrics.focused ? 20 : 14)
            minimumPixelSize: lyrics.line ? Math.max(14, font.pixelSize * 0.72) : 13
            fontSizeMode: Text.HorizontalFit
            horizontalAlignment: lyrics.focused ? Text.AlignHCenter : Text.AlignLeft
        }
        Text {
            id: following
            width: parent.width
            anchors.top: current.bottom
            anchors.topMargin: lyrics.focused ? lyrics.gap : 10
            visible: !!text && (lyrics.focused || (lyrics.height > 103 && current.lineCount === 1))
            text: lyrics.nextLine
            horizontalAlignment: lyrics.focused ? Text.AlignHCenter : Text.AlignLeft
            font.pixelSize: Math.max(14, lyrics.textSize * 0.68)
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            textFormat: Text.PlainText
            color: "#9cffffff"
        }
    }
    Loader {
        anchors.fill: parent
        active: lyrics.immersive
        sourceComponent: Component {
            Item {
                id: ink
                clip: true
                readonly property real band: Math.max(1, Math.min(height * 0.38,
                                                     height - lyrics.insetTop - lyrics.insetBottom))
                readonly property real center: Math.round(Math.min(height / 2, height - lyrics.insetBottom - band / 2))
                readonly property color tint: lyrics.albumTint.hslSaturation > 0.18 ? lyrics.albumTint : "#064676"
                readonly property color dye: Qt.hsla(tint.hslHue, Math.max(0.88, tint.hslSaturation), 0.255, 1)
                readonly property color light: Qt.hsla(tint.hslHue, 0.85, 0.83, 1)
                readonly property int pageStart: lyrics.timed ? Math.floor(Math.max(0, lyrics.litCount - 1) / 28) * 28 : 0
                readonly property var phrase: lyrics.letters.slice(pageStart, lyrics.timed ? pageStart + 28 : undefined)
                readonly property int splitAt: {
                    if (phrase.length <= 12) return 0
                    const middle = Math.ceil(phrase.length / 2)
                    for (let step = 0; step <= Math.min(5, Math.floor(middle / 3)); ++step) {
                        for (const pos of [middle + step, middle - step]) {
                            if (/[\s，。！？、,.!?]/.test(phrase[pos - 1])) return pos
                        }
                    }
                    return middle
                }
                readonly property string brush: brushFont.status === FontLoader.Ready ? brushFont.name : "KaiTi"
                readonly property bool animate: lyrics.active && lyrics.playing && !lyrics.seeking
                readonly property string phraseText: phrase.join("")
                readonly property real progress: {
                    if (!lyrics.timed) return phrase.length
                    const count = lyrics.litCount
                    if (!count) return 0
                    const start = lyrics.offsets[count - 1]
                    const end = count < lyrics.offsets.length ? lyrics.offsets[count] : lyrics.endMs - lyrics.startMs
                    const elapsed = lyrics.sampleMs + lyrics.drift - lyrics.startMs - start
                    const duration = Math.max(1, Math.min(1100, end - start))
                    return count - 1 - pageStart + Math.max(0, Math.min(1, elapsed / duration))
                }
                FontLoader { id: brushFont; source: "qrc:/fonts/MaShanZheng-Regular.ttf" }
                NumberAnimation {
                    id: arrive
                    target: stroke
                    property: "opacity"
                    from: 0.28
                    to: 1
                    duration: 200
                    easing.type: Easing.OutQuad
                }
                onAnimateChanged: if (!animate && arrive.running) arrive.complete()
                onPhraseTextChanged: {
                    if (animate && phraseText) arrive.restart()
                    else if (arrive.running) arrive.complete()
                }
                Canvas {
                    width: 240
                    height: 160
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: ink.center - height / 2
                    scale: Math.min(parent.width / width, parent.height * 1.4 / height)
                    opacity: 0.18
                    property color washColor: ink.dye
                    onWashColorChanged: requestPaint()
                    onPaint: {
                        const context = getContext("2d")
                        context.clearRect(0, 0, width, height)
                        const glow = context.createRadialGradient(120, 80, 3, 120, 80, 80)
                        glow.addColorStop(0, washColor)
                        glow.addColorStop(1, Qt.rgba(washColor.r, washColor.g, washColor.b, 0))
                        context.fillStyle = glow
                        context.fillRect(0, 0, width, height)
                    }
                }
                Text {
                    id: wash
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Math.round(ink.center - height / 2)
                    width: parent.width * 0.98
                    height: Math.min(parent.height * 0.7, ink.center * 2)
                    opacity: lyrics.line ? 0.87 : 1
                    text: lyrics.title
                    color: lyrics.line ? ink.dye : ink.light
                    textFormat: Text.PlainText
                    font.family: ink.brush
                    font.bold: true
                    font.pixelSize: Math.max(16, Math.round(height))
                    fontSizeMode: Text.Fit
                    minimumPixelSize: 12
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    Behavior on color { enabled: ink.animate; ColorAnimation { duration: 410 } }
                }
                Item {
                    id: stroke
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width * 0.8
                    height: ink.splitAt ? ink.band : Math.min(ink.band, parent.height * 0.28)
                    y: Math.round(ink.center - height / 2)

                    Repeater {
                        model: ink.splitAt ? 2 : 1
                        delegate: Item {
                            id: row
                            required property int index
                            readonly property int first: index ? ink.splitAt : 0
                            readonly property int last: !index && ink.splitAt ? ink.splitAt : ink.phrase.length
                            readonly property real fraction: !lyrics.line ? 1 : Math.max(0, Math.min(1,
                                (ink.progress - first) / Math.max(1, last - first)))
                            width: stroke.width
                            height: stroke.height / (ink.splitAt ? 2 : 1)
                            y: index * height

                            component BrushText: Text {
                                width: row.width
                                height: row.height
                                text: !lyrics.title && !lyrics.line ? "等待播放" :
                                      ink.phrase.slice(row.first, row.last).join("").trim()
                                textFormat: Text.PlainText
                                font.family: ink.brush
                                font.bold: true
                                font.pixelSize: Math.max(16, Math.round(height * 0.88))
                                fontSizeMode: Text.Fit
                                minimumPixelSize: 12
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            BrushText {
                                id: underlay
                                color: ink.light
                                style: Text.Raised
                                styleColor: "#b0000000"
                            }
                            Item {
                                clip: true
                                width: row.fraction >= 1 ? row.width : (row.width - underlay.contentWidth) / 2
                                       + underlay.contentWidth * row.fraction
                                height: row.height
                                visible: row.fraction > 0
                                BrushText { color: "#fffdf7" }
                            }
                        }
                    }
                }
            }
        }
    }
}
