# 回归测试

## 自动化

Linux 激活 ESP-IDF v6.1.1，先[构建固件](../README.md#构建固件)以获取 cJSON。模拟器测试需另行[构建模拟器](../simulator/README.md)。在仓库根目录执行以下命令。

```bash
sh tests/preferences/run.sh
sh tests/weather/run.sh
ctest --test-dir simulator/build --output-on-failure
```

- 偏好测试用内存 NVS 与模拟时间检查异常配置、合并写入、重试、断网恢复和校时优先级，不修改系统时间。
- 天气测试覆盖缓存期限、响应解析和日出日落估算。模拟器检查音乐触控、歌词扫色、控制中心和桌面湖景，验证控制中心底色不随昼夜变化。
- `computer_cards` 检查横滑换页、首尾回弹、点按不换页、固定底栏、弹层手势与断线后重新采样。
- Windows 构建及 CTest 见 [Qt 助手](../companion/README.md#构建和部署)。

## 实板

- Windows 端 `glance_desktop_sensors_tests.exe --live` 打印三次真实采样。`glance_desktop_audio_tests.exe --verify-session` 用专用静音会话验证分组调节并恢复。`glance_display_brightness_tests.exe --verify-write` 会将外屏亮度改变一个百分点并恢复，仅在需要实测时运行。
- `glance_computer_page_tests.exe --capture` 在当前目录输出两种窗口尺寸的状态及控制页预览。无窗口环境设置 `QT_QPA_PLATFORM=offscreen` 和 `QT_QUICK_BACKEND=software`。
- 板端回归包含桌面扩展的读数、设备名、异常帧、重复帧和断联清理。实机再检查接入耳机后输出列表、三路音量、外屏和场景动作。

1. 先退出助手、释放调试串口。Linux 安装 pyserial 后运行 `python3 tests/usb_metrics_test.py`，验证 GL1 会话、超时、媒体与封面。脚本会发送测试数据。
2. Windows 打开 QQ 音乐并保留曲目，在 `companion/` 运行 `python tests/usb_lyrics_hil.py build-win/GlanceCompanion.exe`，检查换句、重复、替换和清空。
3. 恢复助手，检查 USB 拔插、键鼠电量、双端暂停、切歌、拖动、音量及回执。连续控制 20 次，目标至少 19 次在 1 秒内生效。
4. 检查四角触摸、亮度、Wi-Fi 重连、BLE 共存、校时、离线缓存与重启恢复。长测目标为连续 2 小时无异常重启。完全断电测试单独记录 RTC 供电。
5. [副屏](../firmware/modules/usb_screen/README.md) 需配套发送端。验证枚举、连续显示与长按退出。

记录板型、固件版本、预期和实测。日志脱敏，模拟截图不能证明实板效果。
