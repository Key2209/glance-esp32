# Glance 开发速读

Windows 本地开发 Qt 6.9.3 MinGW64，CH343 直连（常用 COM4，921600）。Linux 经 SSH 使用 ESP-IDF v6.1.1 在 `~/esp/v611/bs/glance/firmware` [构建固件](../README.md#构建固件)，USB Serial/JTAG 用于烧录和诊断。修改后同步对应分支的两端源码，保留 NVS，不记录密码，不改厂商示例，未经授权不提交。

| 任务 | 入口 |
| --- | --- |
| 构建 P4、烧录 | [固件命令](../README.md#构建固件) |
| 串口、QQ 音乐、键鼠 | [Qt 助手](../companion/README.md) |
| 时钟、音乐、触控 | [界面](../firmware/ui/README.md) · [模拟器](../simulator/README.md) |
| 模块边界、无线、天气 | [架构](architecture.md) |
| 消息格式、回执 | [GL1](../protocol/README.md) |
| 回归与实板检查 | [测试](../tests/README.md) |

当前媒体控制依赖助手。独立 HID、局域网配对和 Windows 副屏发送端尚未实现。

