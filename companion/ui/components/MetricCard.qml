import QtQuick 2.15
import QtQuick.Controls 2.15

Card {
    id: metric
    property string title
    property var history: []
    property color accent: GlanceTheme.accent
    property bool expanded: false
    implicitHeight: expanded ? 284 : 172

    Label {
        x: 22; y: 18
        text: metric.title
        color: GlanceTheme.muted
        font.weight: Font.DemiBold
    }
    Label {
        x: 22; y: 42
        text: metric.history.length && companion.fresh ? metric.history[metric.history.length - 1] + "%" : "—"
        color: GlanceTheme.text
        font.pixelSize: 32
        font.weight: Font.Bold
    }
    Label {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 18
        anchors.rightMargin: 22
        text: !companion.sampling ? "已暂停" : !metric.history.length ? "等待数据"
              : !companion.fresh ? "数据过期" : companion.sampledAt
        color: companion.sampling && companion.fresh ? GlanceTheme.muted : GlanceTheme.warning
        font.pixelSize: 12
    }
    LineChart {
        anchors.fill: parent
        anchors.leftMargin: 22
        anchors.rightMargin: 22
        anchors.topMargin: 88
        anchors.bottomMargin: metric.expanded ? 40 : 15
        values: metric.history
        lineColor: metric.accent
        opacity: companion.fresh ? 1 : 0.4
    }
    Label {
        visible: metric.expanded
        x: 22; y: parent.height - 30
        text: metric.history.length ? "最近 " + metric.history.length + " 秒" : "暂无数据"
        font.pixelSize: 12
        color: GlanceTheme.muted
    }
}
