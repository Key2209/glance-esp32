# 无线组件

`radio_submit` 非阻塞投递，`radio.c` 串行处理，`radio_poll` 读取快照。扫描最多 16 项，每页 4 项。首次启动 Wi-Fi 开、BLE 关，之后恢复保存值。

- `wifi_manager.c` 支持 2.4 GHz 开放网络及 WPA2/WPA3 个人网络。取得 IP 才报告联网并更新 `glance_net/station`。NVS 未加密，密码不得进入快照或日志。
- 意外断线按 1–64 秒退避重连，认证失败等待处理。主动断开停止本轮重试，重启或重新开启 Wi-Fi 仍可恢复。「忘记网络」清除凭据并断开。
- `ble_manager.c` 经 C6 Hosted VHCI 启动 NimBLE，扫描 5 秒，按地址去重。仅支持一条 GAP 连接，无蓝牙音频、绑定和 GATT 业务。关闭时保留共享传输。

Hosted 等待从机超时可能复位，先核对 SDIO 接线和 C6 固件。
