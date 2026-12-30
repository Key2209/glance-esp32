# 余光 · Glance

微雪 ESP32-P4-WIFI6-Touch-LCD-7B 桌面终端，1024×600，LVGL 9.5。可独立显示天气和时间，连接 [Windows 助手](companion/README.md) 后同步电脑状态、键鼠电量、媒体与歌词。

## 使用

- **桌面** 点气温或湖景查看天气，点城市切换定位。湖景随日出日落和天气变化。断网可用缓存，完全断电计时需 RTC 备用供电。
- **下拉** 从顶部下滑打开居中快捷面板。点圆形图标切换无线，点名称进入详情。右上角打开完整控制中心。
- **电脑** 在标题或卡片上左右滑动，切换「电脑概览」「性能趋势」「网络速率」。圆点只表示位置。离开再返回时保留当前页，重启后回到概览。
- **电脑底栏** 查看键鼠电量，点当前音频输出可直接选设备。点「电脑控制」分应用调音量、调外屏亮度或运行场景。板载屏幕亮度独立。
- **音乐** 点封面切换布局，点歌词进入纯歌词。轻触唤醒控件，拖动进度条后松手跳转。返回键依次退出纯歌词和音乐页。
- **游戏模式** 在控制中心选择 PS1、3D 飞行、GBA 或 Quake 3D，点「重启并开始」。原生飞行无需 SD 卡，GBA ROM 放在 `/roms/gba/`，Quake 数据放在 `/id1/pak0.pak`。PS1 需要 CUE 和 BIN，游戏中可从菜单返回 Glance。详见[游戏分区安装和操作说明](game/README.md)。

模拟器预览 · [桌面](simulator/previews/clock-desktop.png) · [控制中心](simulator/previews/clock-center.png) · [天气](simulator/previews/clock-scenes.png) · [昼夜缩时](simulator/previews/clock-day.webp)

[滑动演示](simulator/previews/computer-swipe.webp) · [电脑概览](simulator/previews/computer.png) · [性能趋势](simulator/previews/computer-performance.png) · [网络速率](simulator/previews/computer-network.png) · [电脑控制](simulator/previews/desktop-controls.png) · [音频输出](simulator/previews/desktop-outputs.png)

## 构建固件

适用 P4 rev 3.x、Flash 与 PSRAM 各 32 MiB。开发环境统一使用 ESP-IDF v6.1.1。Linux 安装[字体依赖](firmware/ui/README.md)，首次构建需要网络或组件缓存。

在 IDF 虚拟机的新 Bash 终端运行 `glance6` 可激活 v6.1.1 并进入 `~/esp/v611/bs/glance/firmware`。只切换环境用 `idf61` 或 `idf6`。非交互 SSH 可直接执行以下命令。

```bash
. "$HOME/esp/v611/bs/glance/tools/glance-env.sh"
idf.py -B build-usb-debug -DGLANCE_USB_DEBUG=ON build
```

组件版本由 `firmware/dependencies.lock` 锁定。其他目录布局可先激活 ESP-IDF v6.1.1，再从仓库根目录构建。

```bash
cd firmware
idf.py -B build-usb-debug -DGLANCE_USB_DEBUG=ON build
```

已备份、引导程序和分区表匹配时，释放串口后执行 `idf.py -B build-usb-debug -p /dev/ttyACM0 app-flash`。按实机替换端口。保留 NVS，勿用于 rev 1.x。板载 C6 需要匹配的 ESP-Hosted 固件，P4 烧录不会更新 C6。

## 开发

[交接速读](docs/desktop-app-handoff.md) · [架构](docs/architecture.md) · [GL1 协议](protocol/README.md) · [模拟器](simulator/README.md) · [测试](tests/README.md)

## 游戏模式

控制中心的游戏模式现在包含 PS1、SUN RUN 飞行、GBA 和 Quake 3D。GBA 使用固定版本的 `gpsp-esp32` RV32 动态重编译核心，Quake 使用固定版本的 `esp32-quake` `quakegeneric` 核心。两者都从 SD 卡读取用户自己的游戏文件，工程不包含 ROM、BIOS 或 Quake 商业数据。
