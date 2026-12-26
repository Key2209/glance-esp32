import QtQuick 2.15
import QtQuick.Controls 2.15

Rectangle {
    id: root
    property string label
    property color tone: GlanceTheme.success
    property color fill: GlanceTheme.successSoft
    implicitWidth: contents.implicitWidth + 26
    implicitHeight: 30
    radius: height / 2
    color: fill
    Behavior on color { ColorAnimation { duration: 160 } }

    Row {
        id: contents
        anchors.centerIn: parent
        spacing: 7
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 7
            height: 7
            radius: 4
            color: root.tone
        }
        Label {
            text: root.label
            color: root.tone
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
    }
}
