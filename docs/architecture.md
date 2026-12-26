# 工程分层与板型配置

## 组件边界

`firmware` 是 ESP-IDF 工程，`main` 只组装依赖。`app`、`ui`、`modules/radio` 和选中的板级目录由 `EXTRA_COMPONENT_DIRS` 纳入构建。`simulator` 使用 SDL2，复用 `app.c`、`ui/Sources.cmake` 与无线数据类型，不链接 ESP-IDF。

| 目录 | 负责 | 不负责 |
| --- | --- | --- |
| `firmware/boards/waveshare_p4_7b` | BSP、屏幕方向、触摸、背光、ES8311 扬声器及试听 | 页面和业务判断 |
| `firmware/modules/weather` | HTTPS 城市定位、天气查询、刷新退避和分城市 NVS 缓存 | LVGL、获取 Wi-Fi 密码 |
| `firmware/modules/radio` | Wi-Fi STA、DHCP 事件、SNTP、BLE GAP、工作队列 | LVGL、UI 文案 |
| `firmware/modules/usb_screen` | 可选 USB JPEG 接收、硬件解码、帧队列与 USB 描述符 | Windows IDD、LVGL 页面布局、PC 指标业务 |
| `firmware/app` | 共享状态、时间格式、本地设置 | 网络调用、控件、驱动 |
| `firmware/ui` | 渲染快照、手势、键盘、弹层、操作回调 | 直接访问网络、保存密码、伪造连接成功 |
| `firmware/main` | 首屏、硬件回调、状态交接、设置与时钟恢复、GL1 串口协议 | 模拟数据 |

## 一次开关操作

用户点 Wi-Fi → 界面发 `RADIO_ENABLE` → `main` 非阻塞投递请求 → 无线任务启动 STA 并扫描 → 按无线类型发布最新快照 → LVGL 定时器取回并统一更新顶栏、设置和弹层。连接成功以拿到 IP 为准，BLE 以 GAP 连接事件为准。无线回调不操作控件。

首次启动默认打开 Wi-Fi、关闭 BLE，以后按 NVS 保存的开关启动。无线任务在获取 IP 后保存一个可恢复网络。密码只从配网表单传向请求队列，快照只含网络名、连接状态等展示字段。天气任务在连网且时间可信后启动请求，通过队列把结果交给主循环。重连或手动刷新会丢弃前一轮未完成的响应。

## Windows 与独立运行

Windows 上位机通过 CH343 自动握手，发送指标、系统音量、时间、曲目与歌词。板端经相同会话发出媒体操作，执行结果和实际播放状态分别回传。Linux 可同时保留 USB Serial/JTAG 做烧录和只读健康检查。7B 默认打开 GL1，显式指定 `-DGLANCE_USB_DEBUG=OFF` 可关闭。协议细节见 [GL1](../protocol/README.md)。

未连接电脑时，板端仍能调节背光和扬声器，使用 C6 连接 2.4 GHz Wi-Fi 并独立校时、刷新天气。当前仅提供 BLE GAP 功能。板型配置使用 PSRAM 容纳 mbedTLS 动态分配，留出片内 DMA 空间。升级既有构建时检查 `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`、`CONFIG_MBEDTLS_HAVE_TIME_DATE=y`，保留服务器证书校验。

P4 同时启用 `CONFIG_SPIRAM_USE_MALLOC` 和 `CONFIG_LV_USE_CLIB_MALLOC` 时，UI 组件在链接时将 LVGL 的 `lv_malloc_core` 和 `lv_realloc_core` 指向 PSRAM，释放仍由 ESP-IDF 的通用堆管理器处理。这样动态创建控件时可以为 ESP-Hosted 的 Wi-Fi 发送缓冲区保留连续的片内 DMA 内存。模拟器沿用原有分配器。调试串口的 `GL1 HEALTH` 中，`dma_largest` 是采样时可分配的最大连续片内 DMA 块字节数，`uptime_s` 是启动后经过的秒数。

## 板型和资源

当前只有 `waveshare_p4_7b` 一块实际板型。公共配置在 `firmware/sdkconfig.defaults`；芯片、硅片版本、Flash、PSRAM、分区表、C6 总线和 NimBLE 设置在 `firmware/config/boards/waveshare_p4_7b.defaults`。第三方依赖由各组件清单和 `firmware/dependencies.lock` 记录。

新增板卡时添加 `boards/<板名>`、对应的 `config/boards/<板名>.defaults` 和必要的分区表。保留 `board.h` 对外接口。不同总线或芯片确需变化时再添加驱动实现，避免复制页面和通用 Wi-Fi 逻辑。原生 Wi-Fi 板不应依赖此板的 Hosted 组件。

建议各板使用独立构建目录和 `sdkconfig`，例如在 `firmware` 下执行：

```bash
idf.py -B build-7b -DGLANCE_BOARD=waveshare_p4_7b -DSDKCONFIG="$PWD/build-7b/sdkconfig" build
```

默认配置不会覆盖已有 `sdkconfig` 中保存的选项。切换 Flash 容量还要检查分区边界，调整 PSRAM 后要复核帧缓冲和图片缓存。当前页面按 1024×600 排版，其他分辨率需要调整布局。无线开关裁剪的是 Glance 功能代码，不等于删除 BSP 的全部传递依赖。
