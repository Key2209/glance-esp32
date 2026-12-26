pragma Singleton
import QtQuick 2.15

QtObject {
    readonly property bool dark: appearance.dark
    readonly property color background: dark ? "#101318" : "#f5f7fb"
    readonly property color surface: dark ? "#181c24" : "#ffffff"
    readonly property color subtle: dark ? "#282f3b" : "#eff1f6"
    readonly property color border: dark ? "#2a313d" : "#e6eaf0"
    readonly property color text: dark ? "#f0f3f8" : "#17202c"
    readonly property color muted: dark ? "#9da8b8" : "#6e7b8d"
    readonly property color accent: dark ? "#a5b1ff" : "#5262ce"
    readonly property color accentSoft: dark ? "#263052" : "#edf0ff"
    readonly property color success: dark ? "#71d6a3" : "#1c9664"
    readonly property color successSoft: dark ? "#1d3b31" : "#e6f6ef"
    readonly property color warning: dark ? "#edc36d" : "#ae7615"
    readonly property color warningSoft: dark ? "#3b301c" : "#fff5dc"
    readonly property color danger: dark ? "#ff9e9b" : "#c34a53"
    readonly property color dangerSoft: dark ? "#45252d" : "#ffedef"
    readonly property color dangerHover: dark ? "#573039" : "#ffdee2"
    readonly property int radius: 18
}
