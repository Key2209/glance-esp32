import QtQuick 2.15
import QtQuick.Controls 2.15

Flickable {
    id: root
    default property alias sections: column.data
    contentWidth: width
    contentHeight: column.implicitHeight + 8
    boundsBehavior: Flickable.StopAtBounds
    flickableDirection: Flickable.VerticalFlick
    clip: true
    ScrollBar.vertical: ScrollBar {}

    Column {
        id: column
        width: Math.max(0, root.width - 12)
        spacing: 18
    }

    onVisibleChanged: if (visible) fadeIn.restart()
    NumberAnimation {
        id: fadeIn
        target: root
        property: "opacity"
        from: 0.6
        to: 1
        duration: 140
    }
}
