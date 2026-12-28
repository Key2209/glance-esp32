# 无线组件

`radio_submit` 非阻塞投递，`radio.c` 串行处理，`radio_poll` 读取快照。扫描最多 16 项，每页 4 项。首次启动 Wi-Fi 开、BLE 关，之后恢复保存值。

- `wifi_manager.c` 支持 2.4 GHz 开放网络及 WPA2/WPA3 个人网络。取得 IP 才报告联网并更新 `glance_net/station`。NVS 未加密，密码不得进入快照或日志。
- 意外断线按 1–64 秒退避重连，认证失败等待处理。主动断开停止本轮重试，重启或重新开启 Wi-Fi 仍可恢复。「忘记网络」清除凭据并断开。
- `ble_manager.c` 经 C6 Hosted VHCI 启动 NimBLE，扫描 5 秒，按地址去重。仅支持一条 GAP 连接，无蓝牙音频、绑定和 GATT 业务。关闭时保留共享传输。

Hosted 等待从机超时可能复位，先核对 SDIO 接线和 C6 固件。

## 微雪 7B 与 ESP-IDF 6

Glance 使用 ESP-Hosted 2.13.1 和 Wi-Fi Remote 1.6.5。实板 C6 已通过板内 SDIO OTA 更新到同版本的 ESP-Hosted `network_adapter`，由 ESP-IDF v6.1.1 编译。OTA 只传应用镜像，保留 C6 原有引导程序和分区表。P4 的 `app-flash` 不会更新 C6。

C6 上报发送队列后，P4 在握手时预分配两个 30 KiB 的接收缓冲区。若启动在 `bus_sdio_set_rx_buffer_size` 失败，请确认 `CONFIG_ESP_HOSTED_MEMPOOL_PREFER_SPIRAM=y`。新建 IDF 6 配置会自动启用。已有 `sdkconfig` 需在 `idf.py -B build-usb-debug menuconfig` 中搜索并启用此选项，再构建并烧录 P4 应用。正常启动时两端传输大小均为 1536 字节。
