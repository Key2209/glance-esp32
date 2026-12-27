# Glance Companion · Windows

将板载 CH343 接入 Windows，启动 `GlanceCompanion.exe`。首次只接一台带序列号的 CH343（`1A86:55D3`）。自动记住设备并重连。换板时在「设备」依次断开、忘记、重新启用自动连接。连接失败先检查数据线、串口占用和固件 `GLANCE_USB_DEBUG`。

收起到托盘可继续同步，点击托盘或再次启动恢复窗口。关闭主窗口或退出会停止同步。「登录后在托盘启动」默认关闭。声音由 Windows 默认输出设备播放，板端音量独立。

## 音乐与歌词

默认优先 QQ 音乐的 SMTC 会话，必要时尝试窗口兼容。关闭优先选项可跟随系统会话。跳转取决于播放器能力，QQ 音乐跳转失败可恢复主窗口并关闭弹窗。F11 切换全屏，Esc 退出。

Qt 依次尝试本地 LRC、指定的本机接口或实时文件、QQ 音乐在线匹配。无需开启桌面歌词。按播放器毫秒进度换句，普通 LRC 只能估算字间时间，增强 LRC 支持词级时间戳。无时间信息时静态显示。

| 来源 | 设置与排查 |
| --- | --- |
| 本地 | 「设置 → 歌词同步」或 `GLANCE_LYRICS_DIR`，默认递归查找音乐库。支持 `歌手 - 歌名.lrc`、反序和 `_H.lrc`，仅歌名需匹配 `[ar:歌手]`。 |
| 本机 | `GLANCE_MONITOR_PORT` 指定 QQMusicMonitor 端口，0 关闭。`GLANCE_LYRIC_FILE` 指定单行 UTF-8 或带 BOM 的 UTF-16 文件，上限 4 KiB。 |
| 在线 | 默认开启，可在设置关闭。用歌名和歌手搜索，有专辑和曲长时优先同专辑，排除时长相差超过 2 秒的候选。无匹配时仍同步曲目。 |

当前句输出到 `%LOCALAPPDATA%\Glance\GlanceCompanion\current_lyric.txt`。Qt 提取封面主色并压缩字形，P4 本地合成。见 [字体许可](ui/fonts/OFL.txt) 和 [GL1](../protocol/README.md)。

## 键鼠电量

「电脑状态」每 30 秒刷新，也可手动刷新。优先读取 Razer DeathAdder V3 Pro、AULA F87ProV2C Dongle，缺失时尝试已连接蓝牙设备的 Windows 电量属性。AULA 返回 0 按未知处理。无读数先唤醒设备。USB 只同步百分比，板端 20% 及以下标橙。

## 电脑状态和控制

「电脑 → 运行状态」显示活动物理网卡合计的上下行速率、GPU 温度和风扇转速。约每秒刷新一次，速率以 1024 进位。首个样本、网卡切换或计数器重置时可能暂无读数。优先读取 WDDM 显卡数据，温度缺失时尝试系统 NVIDIA 驱动的 NVML，风扇缺失时尝试华硕笔记本 WMI。硬件未提供读数时显示横线。

「电脑 → 电脑控制」支持直接操作，也可从 P4 的电脑页或完整控制中心进入。需使用 Windows 正常运行模式。

- **外屏亮度** 默认通过 DDC/CI 控制唯一可识别的外接显示器，约每 5 秒刷新。请在显示器菜单开启 DDC/CI。镜像、目标不唯一或读取失败时滑杆停用。若使用常驻 Twinkle Tray，在启动助手前同时设置 `GLANCE_TWINKLE_EXE` 为可执行文件绝对路径、`GLANCE_TWINKLE_ID` 为该外屏的 UID（如 `UID4354`，以实际设备为准）。助手用 `--MonitorID` 和 `--Set` 指定目标，仍通过 DDC/CI 回读。去掉两个变量后恢复直接控制。
- **应用音量** QQ 音乐、浏览器和游戏分别控制匹配的 Windows 音频会话。首次使用请先在应用里播放声音，显示的百分比取组内最高值，松手后对同组会话统一设值。浏览器按进程分组。游戏内置常见进程，点「选择游戏」可多选游戏实际运行的 `.exe`，按文件名匹配。「恢复默认」重新启用内置列表。
- **音频输出** 选择耳机、扬声器等已启用输出，最多显示 8 项。切换 Windows 默认多媒体和控制台输出，保留通信设备。依赖 Windows 的非公开 `IPolicyConfig` 接口，单独指定输出的应用可能仍沿用自己的选择。
- **桌面场景** 「工作」「专注」默认留空。点「设置」选择一个或多个可信的 `.exe` 或 `.ahk`，再点「启动」或在 P4 上点对应场景。跨目录启动、快捷键等复杂动作可写在一个本地脚本中。脚本需已安装 AutoHotkey，可用 `GLANCE_AUTOHOTKEY_EXE` 指定解释器绝对路径。启动成功表示进程已创建。配置只保存在本机，板端只收到两个场景的可用状态。请仅连接可信设备。

## 启动参数

切换参数前退出已有实例。`--tray` 托盘启动，`--demo` 离线演示，`--diagnostics` 向标准错误输出 JSON 行。`GLANCE_QQ_ONLY=1` 仅跟随 QQ 音乐。

`--ssh user@host` 通过 Linux 转发 USB Serial/JTAG。需已核验的 SSH 主机、免交互登录、Python 3、pyserial 和空闲调试串口。直连与转发仅一路持有会话。

## 构建和部署

在 `companion/` 运行，使用 Qt 6.9.3 MinGW64、CMake、Ninja。需要 Quick Controls 2、SerialPort、Widgets、Network、Concurrent，以及 .NET Framework 4 编译器和 Windows WinMetadata。

```powershell
$qt = qmake -query QT_INSTALL_PREFIX
cmake -S . -B build-win -G Ninja "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
ctest --test-dir build-win --output-on-failure
windeployqt --release --compiler-runtime --qmldir ui build-win\GlanceCompanion.exe
.\build-win\GlanceCompanion.exe
```

部署时保留同目录的 `GlanceSmtc.exe`。只测核心可在配置时指定 `-DGLANCE_BUILD_GUI=OFF` 并换用 `build-core`。

## 代码入口

`app/` 管理窗口与会话，`ui/` 放 QML，`adapters/windows/` 对接系统与播放器，`core/` 提供业务接口，`adapters/mock/` 用于演示。
