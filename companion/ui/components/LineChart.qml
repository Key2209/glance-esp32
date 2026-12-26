import QtQuick 2.15

Canvas {
    property var values: []
    property color lineColor: GlanceTheme.accent
    onValuesChanged: if (visible) requestPaint()
    onLineColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onVisibleChanged: if (visible) requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        if (!values.length || width <= 8 || height <= 8) return
        var step = (width - 8) / Math.max(1, values.length - 1)
        var lastX = width - 4, lastY = 0
        ctx.beginPath()
        for (var i = 0; i < values.length; ++i) {
            lastX = width - 4 - (values.length - 1 - i) * step
            lastY = 4 + (height - 8) * (1 - values[i] / 100)
            if (i === 0) ctx.moveTo(lastX, lastY)
            else ctx.lineTo(lastX, lastY)
        }
        ctx.strokeStyle = lineColor
        ctx.lineWidth = 2.5
        ctx.lineJoin = "round"
        ctx.stroke()
        if (values.length > 1) {
            ctx.lineTo(lastX, height)
            ctx.lineTo(4, height)
            ctx.closePath()
            var fill = ctx.createLinearGradient(0, 0, 0, height)
            fill.addColorStop(0, Qt.rgba(lineColor.r, lineColor.g, lineColor.b, 0.35))
            fill.addColorStop(1, Qt.rgba(lineColor.r, lineColor.g, lineColor.b, 0.02))
            ctx.fillStyle = fill
            ctx.fill()
        }
        ctx.beginPath()
        ctx.arc(lastX, lastY, 3.5, 0, 2 * Math.PI, false)
        ctx.fillStyle = lineColor
        ctx.fill()
    }
}
