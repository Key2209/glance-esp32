import QtQuick 2.15

Rectangle {
    id: card
    radius: GlanceTheme.radius
    color: GlanceTheme.surface
    border.color: GlanceTheme.border
    Rectangle {
        z: -1
        y: 3
        width: card.width
        height: card.height
        radius: card.radius
        color: GlanceTheme.dark ? "#19000000" : "#071b305e"
    }
}
