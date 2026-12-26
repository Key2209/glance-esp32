import QtQuick 2.15

Item {
    id: artwork
    property string source
    property bool playing
    property bool miniature
    readonly property int corners: Math.round(Math.max(7, Math.min(26, width * 0.055)))
    scale: playing || miniature ? 1 : 0.94
    Behavior on scale { NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }

    Repeater {
        model: artwork.miniature ? 0 : 6
        delegate: Rectangle {
            anchors.fill: parent
            anchors.margins: -(index * 3)
            transform: Translate { y: 5 + index * 2 }
            radius: artwork.corners + index * 4
            color: "#09000000"
        }
    }
    Landscape {
        anchors.fill: parent
        cornerRadius: artwork.corners
        sunset: true
        visible: cover.opacity < 1
    }
    Canvas {
        id: cover
        anchors.fill: parent
        property string loadedSource
        property bool ready: false
        opacity: ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 220 } }
        function reload() {
            if (loadedSource) unloadImage(loadedSource)
            loadedSource = artwork.source
            ready = false
            if (loadedSource) {
                loadImage(loadedSource)
                if (isImageLoaded(loadedSource)) requestPaint()
            } else requestPaint()
        }
        Component.onCompleted: reload()
        Connections {
            target: artwork
            function onSourceChanged() { if (cover.available) cover.reload() }
        }
        onAvailableChanged: if (available && loadedSource !== artwork.source) reload()
        onImageLoaded: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            if (!loadedSource || !isImageLoaded(loadedSource)) return
            ctx.save()
            ctx.beginPath()
            ctx.roundedRect(0, 0, width, height, artwork.corners, artwork.corners)
            ctx.clip()
            ctx.drawImage(loadedSource, 0, 0, width, height)
            ctx.restore()
            ready = true
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: artwork.corners
        color: "transparent"
        border.color: "#20ffffff"
    }
}
