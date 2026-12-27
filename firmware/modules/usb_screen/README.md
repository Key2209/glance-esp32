# USB 副屏接收端

P4 通过 J1 USB-OTG 高速 Vendor Bulk 接收 `ESP_Extern_Screen`，VID:PID 为 `303A:2987`。Windows 扩展桌面需另配 IDD 与发送端。未实现触摸回传和 UAC 音频。

仅接收 1024×576 JPEG，单帧上限 300000 字节。异常帧丢弃。硬件解码后 UI 复制画面再归还缓冲。长按退出。

在 `menuconfig → Glance USB display` 设置总开关 `GLANCE_USB_SCREEN` 和高速接口 `GLANCE_SCREEN_VENDOR`。`GLANCE_SCREEN_SERIAL` 仅用于 USB Serial/JTAG 协议测试，默认关闭。
