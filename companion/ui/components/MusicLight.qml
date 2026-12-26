import QtQuick 2.15

Item {
    id: light
    property color base
    property color accent
    property bool alternate: false
    property bool initialized: false
    onBaseChanged: Qt.callLater(refresh)
    onAccentChanged: Qt.callLater(refresh)
    function refresh() {
        if (!initialized) return
        alternate = !alternate
        layers.itemAt(alternate ? 1 : 0).requestPaint()
    }

    Repeater {
        id: layers
        model: 2
        delegate: Canvas {
            width: 384
            height: 240
            transform: Scale {
                xScale: light.width / 384
                yScale: light.height / 240
            }
            smooth: true
            opacity: light.alternate === (index === 1) ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 550; easing.type: Easing.InOutSine } }
            onPaint: {
                const ctx = getContext("2d")
                const base = light.base
                const glow = light.accent
                const background = ctx.createLinearGradient(0, 0, 305, 240)
                background.addColorStop(0, Qt.lighter(base, 1.24))
                background.addColorStop(0.55, Qt.darker(base, 1.3))
                background.addColorStop(1, Qt.darker(base, 2.95))
                ctx.fillStyle = background
                ctx.fillRect(0, 0, 384, 240)
                function wash(x, y, radius, color, strength) {
                    const pool = ctx.createRadialGradient(x, y, 0, x, y, radius)
                    pool.addColorStop(0, Qt.rgba(color.r, color.g, color.b, strength))
                    pool.addColorStop(1, Qt.rgba(color.r, color.g, color.b, 0))
                    ctx.fillStyle = pool
                    ctx.fillRect(0, 0, 384, 240)
                }
                wash(72, 34, 164, glow, 0.35)
                wash(357, 238, 175, glow, 0.18)
                wash(280, 20, 195, Qt.lighter(base, 1.65), 0.34)
                wash(65, 245, 160, Qt.darker(base, 5.0), 0.7)
            }
        }
    }
    Component.onCompleted: {
        initialized = true
        layers.itemAt(0).requestPaint()
    }
}
