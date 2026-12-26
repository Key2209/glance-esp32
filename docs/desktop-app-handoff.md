# Glance Windows 上位机开发交接说明

本文档用于开启独立会话后继续开发 Windows 上位机，避免重新解释项目背景。上位机是 **余光 · Glance** 的桌面伴侣程序，不替代 ESP32-P4 固件；固件仍在 `firmware/` 中维护。

## 项目背景

- 仓库根目录：`glance/`
- 正式项目名：`余光 · Glance`
- 设备：ESP32-P4 智能桌面辅助终端，当前目标板为微雪 ESP32-P4-WIFI6-Touch-LCD-7B。
- 固件页面包括桌面、电脑、音乐、设置、控制中心，并已经具备 Wi-Fi、BLE 和可选 USB 副屏入口。
- 上位机运行在 Windows，使用当前电脑已经安装的 Qt 版本开发，不要擅自升级或重新安装 Qt。
- UI 使用 QML / Qt Quick；C++ 负责业务、系统适配、通信和模型，QML 不直接调用 Windows API 或网络代码。

## 当前进度

已在 Windows Qt 6.9.3 MinGW 64 位构建 Qt Quick 应用。默认使用 USB 直连，实际入口和操作见 [伴侣程序说明](../companion/README.md)。五个页面可用，支持托盘、可选登录启动、自动重连、系统资源、Windows 默认输出音量、QQ 音乐控制与文字歌词。BLE 与 Wi-Fi 均由板载 C6 提供，天气和 SNTP 独立于电脑运行。当前没有通过蓝牙传输音乐或通过局域网配对。

## 产品目标

上位机是一个常驻 Windows 的 Glance Companion，主要为终端提供：

1. 终端发现、限时配对、信任设备管理和撤销授权。
2. 连接状态、会话状态和错误原因的可视化反馈。
3. CPU、内存等电脑指标采样，并向已授权终端推送带采样时间的数据。
4. 播放器控制：上一曲、播放/暂停、下一曲，以及播放器真实状态回传。
5. 音量与当前媒体信息已接入，通知和 USB 副屏发送端待扩展。

USB 副屏的 Windows IDD、桌面帧获取和 JPEG 发送属于独立的系统组件，先不要把驱动逻辑直接塞进 QML 界面。上位机主界面可以预留副屏状态入口，真正的 IDD/USB 发送模块单独设计。

## 视觉方向

整体风格由实现者发挥，目标是精致、克制、接近 Apple iOS / macOS 的现代系统界面，而不是简单的传统 Windows 表单：

- 浅色和深色主题都要有，默认跟随 Windows 系统主题。
- 使用大圆角卡片、充足留白、层级清晰的排版和柔和阴影。
- 主色建议使用低饱和蓝紫或青绿色作为 Glance 品牌强调色，避免高饱和渐变堆叠。
- 动效短而自然：页面切换、卡片展开、连接状态变化使用轻量过渡；不能影响常驻程序性能。
- 窗口应有清晰的导航层次，建议采用侧边栏或顶部胶囊导航，包含概览、设备、电脑、媒体、设置。
- 所有状态都要有明确的 loading、空状态、成功、失败和离线表现，不能只显示一个 spinner。
- 首版优先做桌面窗口和完整交互闭环，不先追求复杂毛玻璃或第三方视觉依赖。
- 图标优先使用 Qt/项目内资源，避免把系统 emoji 当作正式图标。

## 建议分层

保留现有 `companion/` 作为上位机根目录，但将设计文档逐步落成可构建的 Qt 工程。建议首版结构如下：

```text
companion/
├── CMakeLists.txt
├── app/
│   ├── main.cpp
│   ├── AppController.*
│   └── AppContext.*
├── core/
│   ├── pairing/          # 配对、信任、会话校验
│   ├── metrics/          # 指标采样调度和数据模型
│   ├── media/            # 媒体命令与播放器状态
│   ├── connection/       # 连接状态、心跳、重连策略
│   └── models/           # 与 UI 无关的值对象和 Qt model
├── adapters/
│   ├── windows/          # CPU、内存、媒体、凭据/信任存储等 Windows 实现
│   ├── transport/        # WebSocket/TCP/后续 USB 传输实现
│   └── mock/             # UI 开发和演示用假数据实现
├── protocol/             # 双端消息类型、编解码、版本和错误码
├── ui/
│   ├── Main.qml
│   ├── pages/
│   ├── components/
│   ├── dialogs/
│   ├── theme/
│   └── assets/
├── resources/
├── tests/
└── README.md
```

分层约束：

- QML 只负责展示、交互和动画，通过暴露的 ViewModel/Controller 调用业务。
- `core/` 不依赖具体 QML 页面，不直接调用 Win32、播放器 SDK 或 socket。
- `adapters/` 实现接口，把 Windows API、网络库和播放器差异隔离在边界内。
- `protocol/` 只处理消息结构、序列化、版本和错误，不决定授权和 UI 行为。
- `mock/` 必须可替换真实适配器，确保没有设备时也能完整预览 UI。
- 业务状态、连接状态、授权状态和 UI 展示状态分开，不能用“收到消息”冒充“操作成功”。

## 当前通信设计

已落地的串口消息见 [GL1](../protocol/README.md)。Windows 默认使用 CH343 直连，Linux 通过 USB Serial/JTAG 烧录和诊断。Qt 的 `--ssh` 为备用转发路径，同一时刻仅一路持有控制会话。以下是后续局域网 WebSocket 与 JSON 的设计目标。

- Windows 上位机监听连接，ESP32 终端主动连接。
- 双向进行版本协商和心跳。
- 配对需要 Windows 用户限时确认、拒绝或撤销；重连需要重新校验会话。
- 已授权后，上位机推送 CPU、内存和采样时间。
- 终端请求媒体操作，上位机按请求编号回传执行结果，并推送播放器真实状态。
- 终端的天气和 SNTP 校时由固件独立完成，不由上位机伪造。
- 日志不能记录配对凭据、Wi-Fi 密码或长期信任密钥。

未来局域网协议需另行约定版本、消息类型、请求编号、时间单位、会话标识和错误码。GL1 的设备序列号和会话标签不提供网络配对认证。

## 继续联调

1. 在 Windows 构建伴侣程序并运行 CTest。通过 Linux 构建并烧录固件时保留 NVS，确认两端协议一致。
2. 用正常模式或 `--diagnostics` 验证自动握手、系统和媒体回执、重启重连。USB Serial/JTAG 的 `GL1 HEALTH` 可独立查询运行状态。
3. 确认播放器可用后验证命令回执和实际状态。歌词依次采用本地 LRC、用户指定的本机接口或实时文件、QQ 音乐在线 LRC。验证默认开启的「在线匹配 QQ 音乐歌词」时，无需开启桌面歌词。对照 `%LOCALAPPDATA%\Glance\GlanceCompanion\current_lyric.txt`、板端当前行和 `lyricChanges`，检查换句和空行清除。参见[歌词来源和串口测试](../companion/README.md#歌词和播放控制)。

## 开发边界

- 不修改 `demo/`、`esp_demo/`、`p4_desk_ui/` 原始参考工程。
- 不把任何 Wi-Fi 密码、配对密钥、Windows 凭据或测试口令写入源码、日志和提交。
- 不要为了“企业级”过度抽象；接口数量保持少而清晰，只有跨平台或可替换的边界才抽象。
- 不要提交 Git commit，也不要创建新分支，除非用户明确要求。
- 上位机代码可以独立构建，但共享协议和文档时要与 `firmware/` 的命名保持一致。

## 新会话启动语句

新会话只需发送：

> 请先阅读 `glance/docs/desktop-app-handoff.md`、`glance/README.md`、`glance/docs/architecture.md` 和 `glance/protocol/README.md`，然后检查现有 Windows Qt 与 Linux 固件工作区，继续双端联调。

