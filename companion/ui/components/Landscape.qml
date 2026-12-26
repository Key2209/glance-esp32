import QtQuick 2.15

Canvas {
    property int cornerRadius: 12
    property bool sunset: false
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onSunsetChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        ctx.save()
        ctx.beginPath()
        ctx.roundedRect(0, 0, width, height, cornerRadius, cornerRadius)
        ctx.clip()
        var sky = ctx.createLinearGradient(0, 0, 0, height)
        sky.addColorStop(0, sunset ? "#de837d" : "#7586e5")
        sky.addColorStop(0.6, sunset ? "#ffcf95" : "#ebcde4")
        sky.addColorStop(1, "#ada7eb")
        ctx.fillStyle = sky
        ctx.fillRect(0, 0, width, height)
        ctx.beginPath()
        ctx.arc(width * 0.67, height * 0.39, height * 0.16, 0, 2 * Math.PI, false)
        ctx.fillStyle = "#fff3d4"
        ctx.fill()
        ctx.scale(width / 240, height / 140)
        ctx.beginPath()
        ctx.moveTo(0, 52)
        ctx.bezierCurveTo(54, 24, 80, 88, 139, 69)
        ctx.bezierCurveTo(177, 55, 205, 45, 240, 62)
        ctx.lineTo(240, 140); ctx.lineTo(0, 140)
        ctx.fillStyle = sunset ? "#bd6a78" : "#958bd6"
        ctx.fill()
        ctx.beginPath()
        ctx.moveTo(0, 89)
        ctx.bezierCurveTo(58, 89, 98, 44, 150, 82)
        ctx.bezierCurveTo(176, 97, 203, 76, 240, 71)
        ctx.lineTo(240, 140); ctx.lineTo(0, 140)
        ctx.fillStyle = sunset ? "#834d74" : "#6266bb"
        ctx.fill()
        ctx.beginPath()
        ctx.moveTo(0, 83)
        ctx.bezierCurveTo(87, 136, 147, 86, 240, 95)
        ctx.lineTo(240, 140); ctx.lineTo(0, 140)
        ctx.fillStyle = sunset ? "#4a375d" : "#3e498d"
        ctx.fill()
        ctx.restore()
    }
}
