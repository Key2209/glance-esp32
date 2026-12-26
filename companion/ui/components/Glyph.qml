import QtQuick 2.15

// All icons share a 24-unit grid, independent of system icon fonts.
Canvas {
    id: glyph
    property string name
    property color ink: GlanceTheme.muted
    implicitWidth: 20
    implicitHeight: 20
    onNameChanged: requestPaint()
    onInkChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        ctx.save()
        ctx.scale(width / 24, height / 24)
        ctx.lineWidth = 1.8
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        ctx.strokeStyle = ink
        ctx.fillStyle = ink
        ctx.beginPath()
        switch (name) {
        case "glance":
            ctx.moveTo(2, 12)
            ctx.bezierCurveTo(7, 3, 17, 3, 22, 12)
            ctx.bezierCurveTo(17, 21, 7, 21, 2, 12)
            ctx.moveTo(15, 12)
            ctx.arc(12, 12, 3, 0, 2 * Math.PI, false)
            break
        case "grid":
            for (var i = 0; i < 4; ++i)
                ctx.roundedRect(3 + (i % 2) * 11, 3 + Math.floor(i / 2) * 11, 7, 7, 2, 2)
            break
        case "device":
            ctx.roundedRect(2, 4, 20, 16, 3, 3)
            ctx.moveTo(9, 16.5); ctx.lineTo(15, 16.5)
            break
        case "computer":
            ctx.roundedRect(2, 3, 20, 14, 2, 2)
            ctx.moveTo(12, 17); ctx.lineTo(12, 21)
            ctx.moveTo(8, 21); ctx.lineTo(16, 21)
            break
        case "mouse":
            ctx.roundedRect(5, 2, 14, 20, 7, 7)
            ctx.moveTo(12, 6); ctx.lineTo(12, 10)
            break
        case "keyboard":
            ctx.roundedRect(1.5, 5, 21, 14, 3, 3)
            for (var key = 0; key < 8; ++key)
                ctx.fillRect(5 + 4 * (key % 4), 8.5 + 3 * Math.floor(key / 4), 2, 1.6)
            ctx.moveTo(8, 16); ctx.lineTo(16, 16)
            break
        case "music":
            ctx.arc(5.5, 17.5, 3, 0, 2 * Math.PI, false)
            ctx.moveTo(8.5, 17.5); ctx.lineTo(8.5, 5); ctx.lineTo(20, 3); ctx.lineTo(20, 15)
            ctx.arc(17, 15, 3, 0, 2 * Math.PI, false)
            break
        case "settings":
            for (var row = 0; row < 3; ++row) {
                var y = 5 + row * 7, x = row === 1 ? 15 : 9
                ctx.moveTo(3, y); ctx.lineTo(x - 2.5, y)
                ctx.moveTo(x + 2.5, y); ctx.arc(x, y, 2.5, 0, Math.PI * 2, false); ctx.lineTo(21, y)
            }
            break
        case "expand":
        case "collapse":
            for (var corner = 0; corner < 4; ++corner) {
                ctx.moveTo(9, 3)
                if (name === "expand") ctx.lineTo(3, 3)
                else ctx.lineTo(9, 9)
                ctx.lineTo(3, 9)
                ctx.translate(24, 0)
                ctx.rotate(Math.PI / 2)
            }
            break
        case "lyrics":
            ctx.moveTo(8, 18)
            ctx.lineTo(4, 21)
            ctx.lineTo(4, 17)
            ctx.quadraticCurveTo(2, 16, 2, 14)
            ctx.lineTo(2, 7)
            ctx.quadraticCurveTo(2, 4, 5, 4)
            ctx.lineTo(19, 4)
            ctx.quadraticCurveTo(22, 4, 22, 7)
            ctx.lineTo(22, 15)
            ctx.quadraticCurveTo(22, 18, 19, 18)
            ctx.closePath()
            ctx.moveTo(7, 9); ctx.lineTo(17, 9)
            ctx.moveTo(7, 13); ctx.lineTo(14, 13)
            break
        case "album":
            ctx.roundedRect(3, 3, 18, 18, 3, 3)
            ctx.moveTo(17, 12)
            ctx.arc(12, 12, 5, 0, 2 * Math.PI, false)
            ctx.moveTo(12, 12); ctx.lineTo(12, 12)
            break
        case "previous":
        case "next":
        case "play":
            if (name === "previous") {
                ctx.translate(24, 0)
                ctx.scale(-1, 1)
            }
            if (name !== "play")
                ctx.fillRect(17.5, 4, 2.5, 16)
            ctx.moveTo(5, 4); ctx.lineTo(name === "play" ? 19 : 16, 12)
            ctx.lineTo(5, 20); ctx.closePath(); ctx.fill()
            break
        case "pause":
            ctx.fillRect(5, 4, 5, 16); ctx.fillRect(14, 4, 5, 16)
            break
        case "volume":
        case "muted":
            ctx.moveTo(3, 9); ctx.lineTo(7, 9); ctx.lineTo(12, 5)
            ctx.lineTo(12, 19); ctx.lineTo(7, 15); ctx.lineTo(3, 15); ctx.closePath()
            if (name === "muted") {
                ctx.moveTo(16, 10); ctx.lineTo(21, 15)
                ctx.moveTo(16, 15); ctx.lineTo(21, 10)
            } else {
                ctx.moveTo(15.5, 9); ctx.bezierCurveTo(17.6, 10.5, 17.6, 13.5, 15.5, 15)
                ctx.moveTo(18.5, 6.5); ctx.bezierCurveTo(22, 9.5, 22, 14.5, 18.5, 17.5)
            }
            break
        case "stop":
            ctx.roundedRect(5, 5, 14, 14, 2, 2)
            ctx.fill()
            break
        }
        ctx.stroke()
        ctx.restore()
    }
}
