# 余光 · Glance Companion

Windows 版默认连接 Glance P4，支持 USB 热插拔、电脑状态同步、系统媒体控制、封面、文字歌词和系统音量。USB 通道传输控制指令和显示数据，声音仍由 Windows 选择的输出设备播放。

## 第一次连接

1. 确认 P4 固件启用了 `GLANCE_USB_DEBUG`。将板载 CH343 转串口接到 Windows，启动 `GlanceCompanion.exe`。Linux 虚拟机可保留独立的 USB Serial/JTAG 接口用于烧录。直连无需 Wi-Fi、蓝牙或 SSH。
2. 程序会自动找到带序列号的 CH343（`1A86:55D3`）。第一次连接时只保留一台匹配设备。看到「已连接」后，打开「电脑」查看 CPU 和内存，检查板端是否同步。
3. 在 QQ 音乐或其他接入 Windows 媒体会话的播放器中播放一首歌。打开「媒体」查看曲目、歌手、专辑、封面、进度和歌词。Qt 和板端按当前播放器的能力启用控制。音量滑条及静音按钮控制 Windows 默认多媒体输出，影响使用该输出的所有应用。
4. 点「收起到托盘」保持同步。单击或双击托盘图标、从右键菜单选择「显示余光」，或再次启动程序，都能恢复已有窗口。关闭主窗口或从托盘选择「退出」会停止同步和板端控制。

**插线即用需要后台进程。** 在「设置」开启「登录 Windows 后在托盘启动」，下次登录当前账户时程序会自动运行并等待接入。此项默认关闭，仅用于 USB 直连。移动或替换可执行文件后请重新检查该设置。退出程序后，当前固件无法独立向 Windows 发送媒体键。

首次握手后程序记住转串口的序列号。COM 编号改变或拔插同一台设备时，程序会自动重连。主动点「设备 → 断开并暂停」后，本次运行期间会暂停重连。需要换板时，依次点「断开并暂停」和「忘记此设备」，接入新板后点「开启自动连接」。只连接可信设备，串口标识不提供身份认证。

## 键鼠电量

进入「电脑状态」查看鼠标和键盘的设备名及电量。有效读数也会出现在概览顶部，点击可跳到详情。20% 及以下显示琥珀色，10% 及以下显示红色。P4 在「电脑」页底部显示两块电池，低电量用橙色提示。演示模式的数值仅供预览。

程序启动时和每 30 秒在后台查询一次，也可点击「刷新电量」。打字、移动鼠标等输入内容不会被采集。设备名仅在本机展示，USB 电量消息仅携带会话、序号及两个读数。

- 优先查询 Razer DeathAdder V3 Pro 和 AULA F87ProV2C Dongle 对应的 HID 接口。接收器能被识别时可显示型号，型号出现不代表无线设备已响应。其他 2.4 GHz 接收器需要各自的协议支持。
- 某一类设备没有有效读数时，程序尝试使用同类已连接蓝牙设备的 Windows 电量属性。只接受能关联到对应鼠标或键盘的设备，忽略已断开设备保留的电量。
- 若看到「暂无读数」，可先唤醒键鼠，确认正在使用对应接收器或已连接的蓝牙设备，再点击「刷新电量」。若仍无读数，可能是接收器未响应、协议不同或设备未暴露电量。AULA 接收器返回的 0 无法区分无响应和耗尽，按未知处理。

## 歌词和播放控制

默认开启「优先跟随 QQ 音乐」。即使浏览器正在播放视频，QQ 音乐有曲目时，播放控制和歌词也会跟随它。上位机先选择 QQ 音乐的 Windows 媒体会话，找不到时尝试读取 QQ 音乐窗口。窗口兼容模式可能缺少封面、专辑或部分控制。关闭此选项后跟随 Windows 当前媒体会话。

「媒体」页右上角可切换歌词与封面视图。按 F11 切换全屏，按 Esc 退出。全屏歌词会隐藏控件，移动鼠标或轻触可唤醒。Qt 在后台提取专辑主色，缓存 320×320 JPEG，按需发送给 P4，旧设备或解码失败时使用 96×96 RGB565。缺少封面时使用默认配色。

选择「歌词视图」并按 F11 可预览动态排版。全屏只保留专辑配色的歌名底图和当前句，轻触或移动鼠标可唤醒控件。P4 可直接轻点音乐页歌词进入。字体 Ma Shan Zheng 及其 SIL Open Font License 随程序内置，见 [字体许可](ui/fonts/OFL.txt)。无需另装字体、Python 或录屏软件。

全屏歌词固定居中，换句用 200 ms 淡入。高亮按字间时间连续推进，普通 LRC 的字间时刻为估算。暂停时停止推进，播放器状态由 Windows 媒体事件和定时采样共同更新。QQ 音乐会话峰值和按字间时刻估算的重音只用于电脑端非全屏歌词视图，助手不再发送重音消息。程序不使用麦克风，不保存声音。

伴侣程序在后台完成断行、字体栅格化和压缩。P4 按需请求歌名、当前句与下一句字形，按帧在本地合成，无需持续传输视频。单项最多 34 个 Unicode 码点，超长、传输失败或旧固件下仍可使用原有文字同步。

支持带有 `<mm:ss.xx>` 字词时间戳的增强 LRC。普通 LRC 按行起止时刻插值，实际咬字可能有偏差。无时间的单句文件仅显示整句。歌曲信息、当前句和原有文字输出路径保持兼容。

日常只需运行 QQ 音乐和上位机，无需开启桌面歌词或安装第三方程序。Qt 依次尝试本地 LRC、用户指定的本机接口或实时文件、内置 QQ 音乐在线 LRC。没有匹配的文字时，板端仍显示曲目信息。

「设置 → 歌词同步 → 在线匹配 QQ 音乐歌词」默认开启。Qt 仅将 QQ 音乐当前曲目的歌名和歌手发给 QQ 音乐搜索，核对匹配结果后按歌曲标识请求普通 LRC 文本。程序不发送其他播放器的曲目信息，不访问账户或加密缓存。关闭此项后不再发起在线查询，也可在启动前设置 `GLANCE_ONLINE_LYRICS=0`。

Qt 会尝试不同的歌名和署名形式，快捷搜索最多三组查询、四个候选。未命中时还可通过歌手的专辑目录核对专辑、版本、歌手及曲长，确认相符后尝试对应曲目。程序跳过空歌词并在内存中缓存成功结果。网络异常时约 3–30 秒重试，未命中时约 15–90 秒重试。公开在线来源可能缺少播放器内可见的版本。Qt 按播放时间和 LRC 时间戳选取当前一句，以 UTF-8 写入 `%LOCALAPPDATA%\Glance\GlanceCompanion\current_lyric.txt`，并独占 USB 串口向板端发送同一句。空行会清空输出和板端歌词。可将 `GLANCE_LYRIC_OUTPUT` 设为其他绝对路径。

- **文字歌词** 在「设置 → 歌词同步」选择存放 LRC 文件的目录。默认递归查找 Windows 音乐库。启动前设置的 `GLANCE_LYRICS_DIR` 可覆盖已保存的初始目录。程序按播放时间选择当前一句，传送歌名、歌手和当前行，板端用本地字库显示。
- **文件匹配** 支持 `歌手 - 歌名.lrc`、`歌名 - 歌手.lrc` 和 QQ 音乐常见的 `_H.lrc` 后缀。只有歌名的文件需带匹配的 `[ar:歌手]`。检查文件内的歌名、歌手标签和时间戳。支持 UTF-8、带 BOM 的 UTF-16 和 GBK，单文件上限 512 KiB。新增文件后可等约 15 秒让程序重新查找。
- **可选本机接口（MonitorFeed）** 如已运行 QQMusicMonitor，可指定其本机明文接口。Qt 核对歌名与歌手后，按播放时间选择当前一句。可用 `GLANCE_MONITOR_PORT` 指定端口，设为 0 可关闭。
- **实时歌词文件** 如果其他软件已输出 `current_lyric.txt`，用「选择文件」指定路径，或设置 `GLANCE_LYRIC_FILE`。支持 UTF-8 和带 BOM 的 UTF-16，最多 4 KiB，每次覆盖一行，清空文件即清除歌词。路径与接口开关自动保存。文件不带曲目信息，首次读取只接受最近 15 秒的更新，切歌后不沿用旧内容，播放中超过 30 秒未更新会停止显示。点「取消使用」可解除文件关联，原文件保留。
- **单独跟随 QQ 音乐** 如需避开浏览器等其他会话，在启动 Qt 前设 `GLANCE_QQ_ONLY=1`。
- **只有歌名和进度** 确认播放器提供播放时间，检查本地 LRC 是否匹配。使用 QQ 音乐在线匹配时，还需确认已开启该选项且电脑能联网。
- **进度条不可拖动** 播放器需开放系统跳转能力。当前版本 QQ 音乐未开放该能力，程序会核对同一首歌的窗口进度条并尝试兼容。必要时恢复 QQ 音乐主窗口，处理登录弹窗。其他播放器未开放跳转时进度只读。
- **音量不可用** 检查 Windows 是否存在可用的默认输出设备。系统音量与 QQ 音乐应用内的音量、P4 本机扬声器音量分别控制。即使没有接入 P4，也可在 Qt 的「媒体」页控制本机播放和系统音量。

## 连接排查和启动参数

「设备」页可查看连接状态及「立即重连」。长时间等待时，请检查 USB 数据线、Windows 是否识别 CH343、串口是否被其他程序占用，以及固件是否启用了通信入口。板端连续 5 秒以上未收到有效电脑采样时会离线。重新接入后等待程序完成握手和首次采样。

同一 Windows 用户只运行一个正式实例。再次启动会恢复已有窗口。切换直连、SSH 或诊断参数前，先退出已有实例。

| 启动命令 | 用途 |
| --- | --- |
| `GlanceCompanion.exe` | 默认 USB 直连，显示主窗口 |
| `GlanceCompanion.exe --tray` | 从托盘启动，托盘不可用时显示窗口 |
| `GlanceCompanion.exe --diagnostics` | 将连接、进度、音量、歌词来源、控制结果和计数以 JSON 行写入标准错误，不记录歌名和歌词正文 |
| `GlanceCompanion.exe --ssh user@host` | 通过 Linux 转发 USB Serial/JTAG |
| `GlanceCompanion.exe --demo` | 预览模拟配对、授权和播放控制，不连接板卡 |

开发验证时先退出正式实例，让 QQ 音乐保留一首已打开的歌曲。执行 `python tests/usb_lyrics_hil.py build-usb/GlanceCompanion.exe`，脚本用临时文字文件测试换句、重复、原子替换和清空。附加 `--title "歌名" --artist "歌手"` 可用模拟本机接口核对匹配和回退。测试使用真实串口，屏幕会短暂显示测试文字，不操作播放器。板端回执确认媒体数据已接收，屏幕效果需另行观察。

使用 SSH 时，把 USB Serial/JTAG 交给虚拟机，关闭占用该端口的监视器。Linux 需要 Python 3、pyserial 和一个可识别的 Espressif USB Serial/JTAG 设备。Windows OpenSSH 需要已核验的主机密钥和免交互登录。程序在远端运行 `python3 -u ~/esp/v555/bs/glance/tools/usb_metrics.py`，请保持脚本和固件版本一致。换通道时可以等待原会话过期。直连与转发不可同时控制同一台板。独立诊断窗口 `GlanceUsbDebug.exe user@host` 也需要独占通道。

## 构建和部署

CMake 使用 Windows 自带的 .NET Framework 4 编译器和系统 WinMetadata 生成 `GlanceSmtc.exe`。打包时将它与 `GlanceCompanion.exe` 放在同一目录，Qt 自动启动并在退出时关闭它。缺少桥接程序时保留 QQ 音乐兼容模式。Windows 直连不需要 Python。执行 `glance_smtc_tests.exe --live` 可单独读取十次活动媒体状态，无需串口，不会发出控制命令。

只复制 `companion/` 源码到 Windows，使用新的本地构建目录。在 Qt Creator 打开 `CMakeLists.txt`，选择带 Quick Controls 2、SerialPort、Widgets、Network、Concurrent 的 Qt 6 Desktop Kit。编译器还需要 Windows UI Automation 和 Core Audio 头文件。已验证 Qt 6.9.3 MinGW 64 位。虚拟机无需安装 Qt。

也可在已初始化 Qt、编译器、CMake 和 Ninja 的 Windows PowerShell 中，从本目录执行以下命令。

```powershell
$qt = qmake -query QT_INSTALL_PREFIX
cmake -S . -B build-win -G Ninja "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
ctest --test-dir build-win --output-on-failure
windeployqt --release --compiler-runtime --qmldir ui build-win\GlanceCompanion.exe
.\build-win\GlanceCompanion.exe
```

在 Linux 的 `glance/firmware` 目录激活 ESP-IDF v5.5.5 后构建带 USB 入口的固件。默认配置关闭该入口。

```bash
idf.py -B build-usb-debug -DGLANCE_USB_DEBUG=ON build
```

仅在现有引导程序、板型和分区表匹配且已备份时，用 `idf.py -B build-usb-debug -p /dev/ttyACM0 app-flash` 写入应用分区。将端口替换为实际设备，写入前先释放该端口。

只运行不依赖 Qt 的核心测试时，在 `companion/` 目录执行以下命令。

```bash
cmake -S . -B build-core -G Ninja -DGLANCE_BUILD_GUI=OFF
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

完整 Windows 测试还包括 LRC 解析和控制指令边界检查。真机通信见 [GL1 协议](../protocol/README.md)。局域网配对尚未接入。
