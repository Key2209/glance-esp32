import QtQuick 2.15
import QtQuick.Controls 2.15

Popup {
    id: popup
    property string heading
    property string explanation
    property string confirmText
    property string cancelText
    property bool destructive: false
    signal confirmed()
    signal cancelled()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 408
    padding: 26
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose
    background: Rectangle {
        color: GlanceTheme.surface
        radius: GlanceTheme.radius
        border.color: GlanceTheme.border
    }
    Overlay.modal: Rectangle { color: "#600e1426" }
    contentItem: Column {
        spacing: 16
        Label {
            width: parent.width
            text: popup.heading
            font.pixelSize: 20
            font.weight: Font.Bold
            color: GlanceTheme.text
        }
        Label {
            width: parent.width
            text: popup.explanation
            wrapMode: Text.Wrap
            lineHeight: 1.3
            color: GlanceTheme.muted
        }
        Row {
            anchors.right: parent.right
            spacing: 12
            AppButton {
                id: cancelButton
                text: popup.cancelText
                onClicked: popup.cancelled()
            }
            AppButton {
                text: popup.confirmText
                primary: !popup.destructive
                destructive: popup.destructive
                onClicked: popup.confirmed()
            }
        }
        Keys.onEscapePressed: popup.cancelled()
    }
    onOpened: cancelButton.forceActiveFocus()
}
