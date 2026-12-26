# USB 副屏模块

该模块是 Glance 的可选扩展能力，不替代局域网 PC 助手的数据同步。默认本地桌面仍由 LVGL 绘制；打开 USB 副屏后，Windows 端生成扩展桌面画面并发送 JPEG，P4 负责接收、硬件解码和显示。

## 连接方式

- `USB 高速副屏`：正式路径，使用板卡 J1 USB-OTG 高速口、UTMI PHY 和 Vendor Bulk 接口，设备标识为 `303A:2987`。
- `开发测试串口`：可选协议测试路径，使用 USB Serial/JTAG 接收相同的帧协议。它与串口日志共用接口，默认关闭，不作为正式 Windows 副屏通道。

## 帧处理

接收链路按“接收 → 压缩帧队列 → P4 JPEG 解码 → UI 复制”分层。当前只接受全屏 `1024×576` JPEG，单帧上限 `300000 B`；帧不完整、尺寸不符或解码失败时丢弃当前帧，不阻塞本地桌面和无线业务。

UI 将解码结果复制到自己的画布缓冲区，再归还 USB 输出缓冲，避免显示刷新和下一帧解码同时访问同一块内存。长按画面可退出副屏并返回本地桌面。

## 配置

在 `idf.py menuconfig` 的 `Glance USB display` 菜单中：

- `GLANCE_USB_SCREEN` 控制整个模块；
- `GLANCE_SCREEN_VENDOR` 控制正式 USB 高速接口；
- `GLANCE_SCREEN_SERIAL` 仅用于内部协议验证，建议保持关闭。

当前实现没有包含 HID 触摸回传、UAC 音频和 Windows IDD 发送端。Windows 扩展桌面需要与 `303A:2987`、`ESP_Extern_Screen` 协议匹配的发送端；普通 USB 数据线或 H1 USB-UART 不等同于 J1 高速 OTG 通道。
