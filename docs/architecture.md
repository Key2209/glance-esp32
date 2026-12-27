# 工程架构

## 数据流

- P4 的 `firmware/main/main.c` 恢复偏好、初始化板卡，每 50 ms 轮询服务并在 LVGL 上下文更新 `desk_model_t`。`app/app.c` 处理本地动作与时间格式，`ui/src/desk_ui.c` 渲染快照、分发操作。
- [模拟器](../simulator/README.md) 复用 app 与 UI，`demo_model.c` 提供模拟数据。硬件适配在 `firmware/boards/waveshare_p4_7b`。
- [Qt 助手](../companion/README.md) 通过 [GL1](../protocol/README.md) 同步电脑状态并执行板端请求。控制结果和实际播放状态分别回传。`main/usb_debug.c` 处理板端收发。
- [无线](../firmware/modules/radio/README.md)、天气和 [USB 副屏](../firmware/modules/usb_screen/README.md) 通过队列交接数据，工作任务不操作控件。

## 时间与天气

`main/preferences.c` 在操作停止约 1.2 秒后保存设置，每小时保存可信时间。默认 UTC+8，优先 SNTP，其次电脑。RTC 无效时显示上次保存的近似时间，无记录显示 `--:--`。

`modules/weather` 在联网且时间可信后查询 Open-Meteo。自动模式用 ipwho.is 按出口 IP 定位，坐标保留两位小数。手选城市跳过定位。每 15 分钟刷新，手动间隔至少 30 秒。同城缓存按可信时钟保留 24 小时。

## 板型与内存

`firmware/sdkconfig.defaults` 和 `config/boards/waveshare_p4_7b.defaults` 提供默认配置，已有 `sdkconfig` 优先。更换板型时单独设置构建目录、SDKCONFIG 和分区表，保留 `board.h` 接口。

mbedTLS 与 LVGL 使用 PSRAM，给 ESP-Hosted 留出片内 DMA 空间。保留 TLS 证书和日期校验、`ui/src/ui_memory.c` 分配包装。排查重启时在同一次串口连接中观察 `GL1 HEALTH` 的 `dma_largest` 和 `uptime_s`。
