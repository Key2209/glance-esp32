import QtQuick 2.15
import "../components"

PageBody {
    id: page
    signal manageDevice()

    DeviceCard {
        width: parent.width
        onManageDevice: page.manageDevice()
    }
    Row {
        width: parent.width
        spacing: 18
        MetricCard {
            width: (parent.width - parent.spacing) / 2
            title: "CPU 使用率"
            history: companion.cpuHistory
        }
        MetricCard {
            width: (parent.width - parent.spacing) / 2
            title: "内存占用"
            history: companion.memoryHistory
            accent: GlanceTheme.success
        }
    }
    PlayerCard { width: parent.width }
}
