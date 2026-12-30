# Glance P4 与 Windows 的 GL1 串口协议

`GLANCE_USB_DEBUG` 支持 CH343 直连 UART0（921600 8N1，无流控）和 Linux `tools/usb_metrics.py` 转发 USB Serial/JTAG。两路独立组帧，单路控制。见[连接说明](../companion/README.md)。

仅用于可信设备。序列号与会话标签不提供认证或加密。

游戏调试仅使用 P4 的 USB Serial/JTAG 直连口，每条命令以 LF 结束。桌面收到 `GL1 GAME PS1`、`GL1 GAME FLIGHT`、`GL1 GAME GBA` 或 `GL1 GAME QUAKE` 会保存设置并重启进入对应模式。这些命令无需会话，不经过 UART0。游戏运行时支持 `GL1 EXIT` 返回桌面和 `GL1 SHOT` 读取画面。截图从 `SCREENSHOT_BEGIN 宽 高 RGB565LE 字节数 CRC32` 开始，若有 `deflate=压缩字节数`，拼接 `SS` 行的 Base64 数据并解码后以 raw DEFLATE 解压。用未压缩像素数据核验 CRC32，末行为 `SCREENSHOT_END`。PS1 沿用上游控制台协议。

## 连接和电脑状态

可打印 ASCII，单空格分隔，LF 结尾。发往固件每行最多 49,151 字节（不含 LF）。十进制数字除时间外无前导零。`tag` 为 8 位小写十六进制。`seq` 采样号和 `id` 控制号在会话内各自递增，范围 1–999999999。

```text
P4 -> PC   GL1 DEVICE GLANCE-P4
PC -> P4   GL1 HELLO <tag>
P4 -> PC   GL1 READY <tag>
PC -> P4   GL1 M <tag> <seq> <cpu> <memory> <HH:mm:ss>
P4 -> PC   GL1 ACK <tag> <seq> <cpu> <memory> <HH:mm:ss>
PC -> P4   GL1 SYS <tag> <seq> <volume> <mute> <unix>
P4 -> PC   GL1 SYSACK <tag> <seq>
PC -> P4   GL1 BAT <tag> <seq> <mouse> <keyboard>
P4 -> PC   GL1 BATACK <tag> <seq>
P4 -> PC   GL1 STALE <tag> <seq>
```

1. 离线时 UART0 每秒广播 `DEVICE`。Qt 识别带序列号的 CH343 后发 `HELLO`，首次 `READY` 后保存序列号。SSH 直接发 `HELLO`。
2. 采样有效时拒绝另一路握手。同源同标签仅重发 `READY`。换来源或标签重置序号、控制、媒体和电脑音量状态。
3. `M` 每秒一条，最多一条待确认，序号必须更新。CPU、内存均为 0–100 整数，时间为 Windows 本地 24 小时制。`ACK` 须全字段匹配，首次确认后开放控制。
4. `ACK` 后并发媒体采集和同序号 `SYS`、`BAT`，后两者各收首条有效帧。默认输出音量 0–100，读取失败或超过 3 秒发 101。静音为 1，否则 0。
5. `unix` 为 UTC Unix 秒，固件接受 `1704067200 <= unix < 4102444800`。网络时间尚未同步时，固件最多每 5 分钟检查一次电脑时间，近似时间或偏差超过 2 秒时校正。`SYSACK` 表示接收了系统状态，不保证本次调整了时钟。
6. `BAT` 的键鼠读数各为 0–100，未知为 101。每 30 秒读取，失败或超过 45 秒发未知。收到有效帧即回 `BATACK`，不阻塞其他发送。
7. 换会话、离线或 5 秒无有效 `BAT` 时清空电量。

只有 `M` 保活。超过 5 秒发 `STALE`，保留最后采样，清除媒体、控制及电脑音量状态。媒体与系统状态各自 5 秒过期。握手超过 10 秒或握手后 5 秒无匹配 `ACK`，Qt 更换标签重连，手动暂停除外。

## 桌面扩展

```text
PC -> P4   GL1 DESK <tag> <seq> <down> <up> <gpu> <fan> <brightness> <music> <browser> <game> <output> <count> <scenes> <check> <names>
P4 -> PC   GL1 DESKACK <tag> <seq>
```

每次 `M` 的 `ACK` 后附带发送，独立回执。只接收当前采样号的第一条有效帧，不延长连接。5 秒无有效帧、掉线或换会话后清空。旧版会忽略此扩展。

- 下行、上行为字节/秒，范围 0–999999999999。GPU 温度 0–150 °C，风扇转速 0–100000 RPM。以上字段用 -1 表示未知。亮度和三组音量为 0–100，101 表示不可用。
- `output` 为当前输出的零基索引，未知为 -1，`count` 为 0–8。`names` 按索引顺序将各设备名编码为 UTF-8（每项 1–63 字节）并分别追加 NUL，再拼接转小写十六进制。`check` 对拼接的原始字节按 `TEXT` 规则计算。无设备时发送 `0 -` 作为校验与名称。
- `scenes` 为 0–3 的位掩码，最低两位依次表示「工作」「专注」是否可用。协议不传脚本或程序路径。`desktopConfirmed` 统计本会话的扩展回执，调试口 `HEALTH` 的 `desk=1` 表示当前快照有效。

## 曲目与歌词

```text
PC -> P4   GL1 TEXT <tag> <seq> <position> <duration> <playing> <check> <payload>
PC -> P4   GL1 SONG <tag> <seq> <mode> <position> <duration> <playing> <check> <runs>
P4 -> PC   GL1 MUSIC <tag> <seq> <check>
```

两个媒体消息共用序号和回执。固件要求序号大于已接收媒体序号且不超过最新电脑采样序号。位置和时长以秒为单位，满足 `0 <= position <= duration <= 65535`，未知时均为 0。`playing` 为 0 或 1。先对原始负载逐字节计算校验值，初始值为 0，每次执行 `check = (check * 31 + byte) & 65535`，再把负载编码为小写十六进制。校验值以十进制发送。

- `TEXT` 依次传输歌名、歌手和当前行三个 UTF-8 字段，每段以 NUL 结束。各段正文分别最多 95、71、384 字节，歌名必填。校验覆盖三个 NUL。板端检查字段数、UTF-8 和控制字符。Qt 依次从本地 LRC、用户指定的本机接口或实时文件、QQ 音乐在线 LRC 选取当前行。空行清除歌词，保留曲目信息。换句可提前触发新一轮采样，沿用正常的序号和回执流程，定时媒体保活继续运行。
- `SONG` 模式 0 清空媒体，校验为 0，负载为空。固件保留模式 1（曲目信息图）和模式 2（附歌词图）供旧版发送端使用。当前 Qt 通过 `TEXT` 发送当前行，可再用 `SYNC` 补充上下文。
- 模式 1 和 2 依次编码 448×104 的曲目信息图和 336×352 的歌词图，按行排列。每个游程字节的高两位为灰度等级，乘以 85 还原为亮度，低六位加一为连续像素数。校验使用游程字节。两张图的解码像素总数必须精确匹配。
- 固件更新媒体模型后发出 `MUSIC`。Qt 核对待确认的标签、序号和校验值。回执只证明模型已更新，实体屏显示效果需现场检查。

## 歌词时间和专辑配色

兼容 `GL1 PULSE <strength>`（1–255）。仅当前通道在线且有曲目播放时计数，无序号、回执、保活或画面变化。当前 Qt 不发送。

```text
PC -> P4   GL1 SYNC <tag> <seq> <positionMs> <startMs> <endMs> <base> <accent> <check> <payload>
```

Qt 收到匹配的 `TEXT` 回执 `MUSIC` 后，先发可选的 `SYNC`，再发 `CAPS`。每个有效媒体序号只接受第一条合法的 `SYNC`，无需额外回执，不延长会话或媒体有效期。重复同句的 `TEXT` 在新数据到达前保留已有时间和上下文。换句会清除旧句时间和上下文，切歌、会话更换或过期时一并清除配色。旧版固件忽略扩展消息，旧版上位机仍可发送单句歌词。

- 三个时间字段为十进制毫秒，范围 0 至 65,535,000。`positionMs` 的整秒部分必须与 `TEXT` 一致。有时间信息时 `startMs < endMs`，采样位置位于两者之间，允许等于起点或终点。没有时间信息时起止时间均为 0。
- `base` 和 `accent` 是 Qt 从封面提取的背景色和强调色，均为六位小写十六进制 RGB。无封面时使用 `273b52` 和 `a4e6d6`。
- 负载依次为上一句 UTF-8、NUL、下一句 UTF-8、NUL、可选的逐字起始时间表。两段正文各最多 192 字节，可为空。时间表按本帧 `TEXT` 当前行的 Unicode 码点排列，每个码点对应一个小端无符号 16 位整数，表示相对 `startMs` 的毫秒偏移。偏移不可递减，且必须小于句长。无时间信息时不带时间表。整个负载最多 1,154 字节，校验和十六进制编码与 `TEXT` 相同。
- 增强 LRC 可以携带词级时间戳，普通 LRC 只有句级时间。Qt 在相邻时间点之间估算每个字的起始时间，普通 LRC 的高亮节奏可能与实际演唱不同。

## 动态歌词字形

```text
PC -> P4   GL1 INKQ <tag> <seq>
P4 -> PC   GL1 INKREQ <tag> <seq> <flags>
PC -> P4   GL1 INK <tag> <seq> <role> <width> <height> <split> <textcheck> <check> <hex>
P4 -> PC   GL1 INKACK <tag> <seq> <role> <textcheck>
```

- PC 在当前媒体的 `SYNC` 和 `CAPS` 之后查询缺失字形。位 1、2、4 依次对应 `T` 歌名、`L` 当前句、`N` 下一句。0 表示没有需要补充的字形。旧固件忽略查询，原有文字传输不依赖字形回执。
- 宽度为 4 的倍数且不超过 768，高度为 1 到 240。单行 `split` 为 0，双行时为第一行的 Unicode 码点数，两行平分偶数高度。歌名单行。文本校验覆盖对应 UTF-8 文本，不含末尾 NUL。下一句需要同序号的有效 `SYNC`。
- `hex` 为 1 到 15000 个游程字节的小写十六进制。高两位乘以 85 为透明度，低六位加一为游程长度，按行连续展开为宽乘高的 A8 字形。`check` 使用与 `TEXT` 一样的滚动校验，覆盖压缩后的原始字节。板端按会话、媒体序号和角色校验，重复或损坏的数据不会覆盖当前显示。
- 换句时对比缓存文本，匹配时直接复用预取字形。切歌、掉线和媒体过期时清空引用。动画和逐字着色由 P4 合成。Qt 诊断中的 `inkConfirmed` 和 `inkBytes` 分别记录匹配回执数和累计字形帧字节数。板端 `HEALTH` 用 `ink_title`、`ink_line`、`ink_next` 表示缓存状态。

## 播放器能力与封面

```text
PC -> P4   GL1 CAPS <tag> <seq> <flags> <coverId>
P4 -> PC   GL1 NEED <tag> <seq> <coverId>
P4 -> PC   GL1 NEEDJ <tag> <seq> <coverId>
PC -> P4   GL1 ART <tag> <seq> <coverId> <check> <hex>
PC -> P4   GL1 ARTJ <tag> <seq> <coverId> <check> <hex>
P4 -> PC   GL1 ARTACK <tag> <seq> <coverId>
```

Qt 在有效 `MUSIC` 后按相同标签和序号发送 `CAPS`。位掩码表示可请求的操作，执行结果看 `RESULT`。

| `flags` 位 | 十进制值 | 操作 |
| --- | ---: | --- |
| 0 | 1 | 上一曲 |
| 1 | 2 | 播放或暂停 |
| 2 | 4 | 下一曲 |
| 3 | 8 | 跳转到指定进度 |

`flags` 为 0 到 15 的十进制位掩码。全部可用时发送 15。`coverId` 为 8 位小写十六进制，`00000000` 表示无封面。板端仅接受当前会话中最新且仍有效的媒体序号。清空媒体后不再接受其能力或封面。

1. 封面编号非零且未命中缓存时，板端在已收到同序号的 `SYNC` 且解码器就绪时发出 `NEEDJ`，其余情况发出 `NEED`。无封面或命中缓存时不发回执。Qt 不等待 `CAPS` 确认，继续正常采样。
2. Qt 只响应与最新媒体和封面编号匹配的请求。`NEED` 对应 `ART`，为 96×96 RGB565，从左上角起逐行排列，每像素低字节在前。原始数据共 18,432 字节，编码为 36,864 个小写十六进制字符。
3. `NEEDJ` 优先对应 `ARTJ`，为 320×320 基线 JPEG，原始文件最多 24,000 字节。Qt 也可以直接用 `ART` 响应。固件将 JPEG 硬件解码到另一块 RGB565 缓冲区，尺寸错误或解码失败时回发同序号的 `NEED` 请求缩略图。
4. 封面消息与 `TEXT` 使用相同的校验和十六进制编码。固件检查当前有效媒体、`CAPS` 的标签、序号和封面编号，以及封面的长度和校验值。全部通过并得到像素后才替换缓存并返回 `ARTACK`。迟到、校验失败或不匹配的消息直接丢弃。封面传输不会延长采样和媒体的 5 秒有效期。

## 控制请求

```text
P4 -> PC   GL1 KEY <tag> <id> <PREV|TOGGLE|NEXT>
P4 -> PC   GL1 KEY <tag> <id> VOL <0-100>
P4 -> PC   GL1 KEY <tag> <id> MUTE <0|1>
P4 -> PC   GL1 KEY <tag> <id> SEEK <seconds>
P4 -> PC   GL1 KEY <tag> <id> <BRIGHT|MUSICVOL|WEBVOL|GAMEVOL> <0-100>
P4 -> PC   GL1 KEY <tag> <id> OUTPUT <0-7>
P4 -> PC   GL1 KEY <tag> <id> SCENE <0|1>
PC -> P4   GL1 RESULT <tag> <id> <result>
P4 -> PC   GL1 DONE <tag> <id> <result>
```

采样有效时 Qt 处理请求。拒绝格式、范围或会话错误，不重复执行旧编号。缓存最多 16 条未确认结果，重复请求只重发缓存。匹配 `DONE` 后移除，重连清空。

P4 只等待一个请求，亮度、音量与进度共用一个排队位置，只保留最后目标。匹配 `RESULT` 后先回 `DONE` 再发送排队项。超过 5 秒本地报 `TIMEOUT`，清空排队并忽略迟到结果。

| 操作 | 执行和确认条件 |
| --- | --- |
| `PREV`、`NEXT` | 请求当前播放器切歌，回读歌名或歌手变化 |
| `TOGGLE` | 在播放和暂停之间切换，回读播放状态变化 |
| `SEEK` | 绝对秒数，不超过曲目时长。优先请求系统会话跳转并回读位置。QQ 音乐未开放系统跳转时，核对目标曲目后使用窗口进度条 |
| `VOL`、`MUTE` | 通过 Windows Core Audio 设置默认多媒体输出的绝对音量或静音状态，读回一致后确认。1 为静音，0 为取消静音 |
| `BRIGHT` | 校验外屏身份，设置 DDC/CI 亮度并回读 |
| `MUSICVOL`、`WEBVOL`、`GAMEVOL` | 设置 QQ 音乐、浏览器、游戏匹配的音频会话并回读 |
| `OUTPUT` | 按最近确认的列表切换默认音频输出，列表改变时拒绝操作 |
| `SCENE` | 仅启动本机配置的工作或专注场景，以成功创建进程为准。失效、未配置或更改后尚未同步的场景不可用 |

结果码为 `OK`、`NO_PLAYER`、`UNSUPPORTED`、`FAILED`、`BUSY` 或 `UNCONFIRMED`。旧命令 `STOP` 仅在系统会话支持时生效，当前 QQ 音乐返回 `UNSUPPORTED`。控制前核对会话、标题和歌手。执行后未能确认时不自动重复操作。后续状态以 `SYS` 和媒体消息为准。协议不传输音频。

## 诊断

- Qt 诊断的 `mouseBattery` 和 `keyboardBattery` 用 -1 表示无读数。`batteryConfirmed` 统计本会话匹配的电量回执，包括两项均未知的帧。板端 `GL1 HEALTH` 的 `mouse` 和 `keyboard` 使用协议值，101 表示未知。

- Qt 主程序加 `--diagnostics` 可在标准错误查看 JSON 行。用 `confirmed`、`systemConfirmed`、`musicFrames` 和 `controlConfirmed` 分别判断采样、系统、媒体和控制结果的回执情况。收到匹配的 `MUSIC` 后更新 `lyricBytes`、`lyricCheck` 和 `lyricChanges`，分别表示本帧歌词正文的字节数、按相同算法计算的校验值（不含末尾 NUL）和本次连接的累计换句数。诊断中不含歌名和歌词正文。
- 直接连接 USB Serial/JTAG 可发送 `GL1 HEALTH` 查看无线、时间、音频、USB 和天气状态。媒体字段中 `sync` 为最近有效的扩展序号，0 表示未同步，`timed` 表示有句级时间，`offsets` 为逐字时间数，`jpeg` 表示解码器就绪，`cover_side` 为当前封面边长。此查询无需会话，不经 UART0 或 SSH 转发脚本。
- Linux 下在 `glance/` 运行 `python3 tests/usb_metrics_test.py` 可检查采样过期与恢复、文字媒体、时间表、系统状态、能力帧、封面解码、回退和缓存复用。测试需独占 USB Serial/JTAG，JPEG 测试使用 Pillow 在内存中生成测试图。先暂停伴侣程序并等待现有会话过期，测试后重新开启自动连接。
