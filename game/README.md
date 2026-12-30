# 游戏模式 · PS1、3D 飞行、GBA 和 Quake 3D

适用于微雪 ESP32-P4-WIFI6-Touch-LCD-7B rev 3.x，32 MiB Flash、32 MiB PSRAM，ESP-IDF v6.1.1。桌面和游戏分别运行。切换时重启，游戏期间暂停桌面、天气和 Qt 助手同步。无需改动 C6 和 Windows 助手。

从「控制中心 → 游戏模式」选择游戏，点「重启并开始」。启动前会检查镜像并保存待提交的桌面设置。

## 这台 7B 已安装的游戏

下表列出本次写入 SD 卡的内容。换卡时需另行复制这些资源。固件不内置游戏光盘、卡带或 PAK。

| 入口 | 卡上文件 | 开始游戏 |
| --- | --- | --- |
| PS1 · [双人 Pong](https://github.com/danhans42/psx_pong) | `/roms/Pong/pong.cue` 和 `pong.bin` | 标题出现后按住 START 再松开。两人共用一套按键，左拍用 ↑↓，右拍用 △ 和 ×。退出用 MENU，避免按 SELECT 重启游戏。 |
| GBA · [2048](https://github.com/wzzt/2048-gba) | `/roms/gba/2048.gba` | START 或 ○ 开始，方向键移动。START 暂停或继续，暂停时 SELECT 重开。 |
| Quake 3D · 雷神之锤一代共享试玩版 | `/id1/pak0.pak` | 在主菜单用 ○ 依次选择 Single Player 和 New Game。进入大厅后走入通道选择难度，× 射击，△ 跳跃。 |

Pong 与 2048 均无背景音乐。本次使用的 Quake 数据来自 `quake106.zip`，不含 CD 音轨。Quake II 的 `baseq2` 数据与此入口不兼容。

## 3D 飞行 · SUN RUN

这款原生小游戏无需 SD 卡。轻触起飞，按住屏幕左侧或右侧转向，松手后停止横移。每避开一道障碍加 10 分，速度随得分提高。撞击后轻触重试，左上角 EXIT 返回桌面。最高分保留到本次退出。游戏在 512×300 的 RGB565 缓冲区内绘制场景，由 PPA 放大至 1024×600。

## PS1

使用 FAT32 卡。把有权使用的自制或备份游戏放在卡根目录的 `roms` 下，每款游戏建一个文件夹。CUE 中的 FILE 名称要与实际文件一致，保留全部音轨。无需另放 BIOS。

```text
roms/
  Demo/
    Demo.cue
    Demo.bin
```

模拟器按路径选择第一个 CUE。支持在游戏中通过 Game List 换盘。记忆卡位于 `/saves/ps1/`，即时存档位于 `/states/ps1/`。设置和选盘记录使用卡根目录的 `glance-ps1-settings.txt` 和 `glance-ps1-game.txt`。挂载失败不会格式化卡。没有卡或找不到 CUE 时，屏幕显示原因后约 5 秒返回桌面。

用触屏手柄的 MENU 打开菜单，方向键选择，○ 确认，× 返回。虚拟手柄默认开启，隐藏后可双击屏幕重新显示。选择 Back to Glance，按两次 ○ 确认。退出会写回记忆卡，按自动存档设置保存进度。写入失败会留在菜单，复位可能丢失尚未保存的进度。

在仓库根目录运行 `python tests/ps1/build.py ps1-check` 可生成原创四色棱镜自检光盘。把 `prism.cue` 和 `prism.bin` 一起复制到卡上的 `/roms/Prism/`，即可测试读盘、即时存档和返回。保存大约 4.3 MiB 的即时存档需要一些时间，显示 Saving 时请保持供电并留卡。

## GBA

把自有的 `.gba` 文件放在卡根目录的 `/roms/gba/`。也会检查 `/roms/` 直属文件，共列出至多 256 个。建议使用容易区分的英文文件名，选择器的点阵字体不支持中文。仅有一款时直接运行。多款时用方向键上下选择、左右翻页，按 START 或 ○ 开始。

画面居中显示为 900×600。○ 对应 A，× 对应 B。使用游戏自身的存档功能后，gpSP 将卡带存档写入 ROM 同目录下的同名 `.sav` 文件。按 MENU 返回桌面，等桌面启动后再取卡。自制测试 ROM 和按键检查方法见 [GBA 自检](../tests/gba/README.md)。

## Quake 3D

把自有的 Quake 数据放在卡根目录的 `/id1/pak0.pak`，其他配套 PAK 放在同一目录。`/sdcard` 是固件挂载点，无需在卡上建立同名文件夹。缺少主资源时会提示并返回桌面。引擎使用单机模式，按 512×300 渲染并放大至 1024×600。

默认方向键前后移动和转向，L/R 横移，START 打开游戏菜单，○ 确认，× 攻击，△ 跳跃。先从游戏菜单保存关卡，再按 MENU 返回桌面。退出时写回引擎配置，不自动保存关卡。

## 首次安装

在 Linux 虚拟机激活 IDF，构建两个应用并检查引导设置、分区表、镜像名称和烧录地址。首次构建需要 GitHub 和 IDF 组件仓库，之后复用 `game/build-7b/` 的源码和构建缓存。

```bash
cd "$HOME/esp/v611/bs/glance"
. tools/glance-env.sh
cd ..
bash game/build.sh
```

新配置已启用回滚和 32 位 Flash 缓存映射。已有的 `firmware/sdkconfig` 可在 `firmware` 下运行 `idf.py -B build-usb-debug menuconfig`，依次启用 `IDF_EXPERIMENTAL_FEATURES`、`BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH` 和 `BOOTLOADER_APP_ROLLBACK_ENABLE`，再从仓库根目录重新构建。游戏分区位于 16 MiB 以上，使用 IDF 标为实验性的四线 Flash 映射选项。更换 Flash 型号后需重新实测。

游戏镜像使用 20 MHz SD 时钟和单块写入。PS1 代码缓存限制为 6 MiB，为即时存档读回和预览图留出内存。已有游戏构建目录时，若检查报告旧配置，在 `game/build-7b/src` 下运行 `idf.py -B ../out menuconfig`，设置 `PCSX_RV32REC_CODE_KB=6144` 并启用 `PCSX_SD_SINGLE_BLOCK_WRITES`，再从仓库根目录构建。

首次安装仅适用于旧版单 factory 分区的 Glance。确认设备型号并释放串口，保持供电稳定。在上面的同一终端、仓库根目录执行。

```bash
python game/install.py --install /dev/ttyACM0
```

脚本先将整片 Flash 读至 `backups/before-games-*/flash.bin`，检查旧分区表、桌面标识和新增区域。布局不符、备份不完整或新分区已占用时停止写入。备份可能含 Wi-Fi 配置，请妥善保管。烧录会更新 P4 引导、分区表、桌面和游戏应用，保留 NVS、PHY 和 SD 卡。首次只执行桌面的 `app-flash` 无法安装新分区。

| 地址 | 内容 | 大小 |
| --- | --- | --- |
| `0x2000` | Glance 引导程序 | 至多 24 KiB |
| `0x8000` | 分区表 | 4 KiB |
| `0x9000` / `0xf000` | 现有 NVS / PHY | 24 KiB / 4 KiB |
| `0x10000` | Glance，factory | 8 MiB |
| `0x1000000` | otadata | 8 KiB |
| `0x1010000` | glance_games，ota_0，分区标签 ps1 | 8 MiB |

## 启动和返回

Glance 用 IDF 的 OTA 回滚机制选择一次游戏启动。四个模式共用游戏分区，启动选项保存在 NVS 的 `glance_game/mode` 中，同时兼容旧的 `flight` 键。游戏分区保持待确认状态，下次复位默认回到 factory。主动换游戏或重开游戏会再次选择游戏分区。若游戏中途异常退出，回桌面后可重新启动。桌面继续使用原串口协议。

## 更新与恢复

分区和引导匹配后，先执行 `bash game/build.sh`。可在仓库根目录分别更新应用。

```bash
idf.py -C firmware -B "$PWD/firmware/build-usb-debug" -p /dev/ttyACM0 app-flash
idf.py -C game/build-7b/src -B "$PWD/game/build-7b/out" -p /dev/ttyACM0 app-flash
```

如需彻底还原安装前的状态，请使用同一台设备自己的完整备份。恢复整片 Flash 会覆盖安装之后修改的设备设置。SD 卡存档独立保留。

## 实现和验证

构建脚本固定 `pcsx-esp32` 的 `dd84609` 及两个依赖子模块、`gpsp-esp32` 的 `0015ff0` 和乐鑫 `esp32-quake` 的 `fe81f28`。完整提交号见 [build.sh](build.sh)。补丁适配 IDF 6.1.1 的 GDMA 字段、独立烧录地址、触屏退出和异常回退。各核心的许可和第三方声明见对应源码目录。工程不附带商业游戏镜像、BIOS 或 Quake 数据。

运行 `python game/check.py` 核对镜像配对，`python tests/game_install_test.py` 检查首次安装保护。模拟器的 `control_center` 测试覆盖模式选择、取消、缺少镜像、失败重试和重复点击。主机飞行测试可以在仓库根目录执行。

```bash
cc -std=c11 -Wall -Wextra -Werror -O2 tests/flight/flight_test.c -lm -o game/build-7b/flight_test
game/build-7b/flight_test
```

### 7B 实板记录

ESP32-P4 v3.2，400 MHz，Flash ID C8 4019，256 KiB L2 缓存，200 MHz PSRAM。以下测试通过 USB Serial/JTAG 操作，截图取自显示缓冲区。

- 正式版的桌面和游戏镜像分别为 7,791,424 和 2,587,840 字节。成功挂载 59,638 MiB 的 SD 卡，识别 GT911 和 ES8311。缺少资源时已验证提示和自动返回。安装上述四个文件后，逐个从 SD 卡读回，CRC32 与源文件一致。
- 正式版用串口模拟按键，抓取并校验 1024×600 画面。2048 已在棋盘上移动方块。Pong 已进入双人对局，画面显示比分 1∶0。Quake 一代识别 339 个资源条目，选择 New Game 后加载 `maps/start.bsp`，显示第一人称场景。实体触控和扬声器效果仍需现场确认。
- 这张 Pong 自制光盘的编号为 `GLNC07701`。游戏直接轮询手柄中断，原先 535 周期的应答会导致标题页无法开始。构建时应用 `pcsx/pong-pad.patch`，仅在这张盘的手柄传输中按 8 位和 0x88 分频设置 1088 周期。记忆卡和其他光盘时序保持原值。
- 飞行待机动画前三个采样窗口合计 9.022 秒提交 544 帧，约 60 帧/秒。抓取截图会短暂停顿。实板截图分辨率为 1024×600，CRC32 校验通过。
- PS1 临时诊断版从 SD 读取自制的 `prism.cue` 和 `prism.bin`。RV32 重编译器分配 6 MiB 代码缓存，GPU 线程在 CPU1 运行，输出 320×240 RGB565。记忆卡写入 128 KiB，即时存档写入 4,456,498 字节并生成预览图。此次即时存档耗时约 16 秒，读回约 2 秒，结果为 ESP_OK。测试目录已清理。其他游戏兼容性和换盘尚待验证。
- 临时诊断版本从 SD 卡运行自制 GBA ROM。动态重编译缓存初始化成功，截图 CRC 校验通过，写入 32 KiB 的存档，读回前四字节为 `47 01 00 00`。临时文件已清理，正式镜像不含诊断程序。
- `python tests/quake/run.py` 在主机上调用上游视频驱动，逐像素核对六帧 512×300 测试图案、双缓冲切换和调色板，并测试输入和音频适配。未测量实机关卡的持续帧率。
