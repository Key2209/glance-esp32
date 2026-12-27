# LVGL 界面与资源

真机和模拟器共用 `Sources.cmake`。`desk_ui_update` 接收快照，操作通过回调发给主循环。界面不直接访问网络或保存凭据。

## 构建依赖

Linux 安装 Python 3、Pillow、DejaVu Sans Regular、Noto Sans CJK Regular 和 Bold。工具在仓库根目录的 `tools/`，许可在 `assets/`。

- `build_clock_font.py` 生成等宽时钟数字。`build_music_font.py` 生成 22/42 像素字库，覆盖 GB2312 与常用标点。修改中文界面文案后按需运行 `python3 tools/prepare_fonts.py`。
- `build_lake.py` 生成索引图。`src/lake.c` 使用 0–79 表示云量，80–143 山林，144–207 水面，208–213 木屋与灯光。

## 刷新

只有桌面显示湖景，按日出日落和天气着色，无坐标时用 06:00 和 18:00。横向 RGB565 缓存约 0.60 MiB。雨雪仅在桌面可见、无弹层且开启动效时刷新。控制中心独立显示纯色时钟和天气卡片。

电脑页在标题、卡片和页码区响应横滑，底栏和全局导航固定。关闭动效时松手直接换页。性能与网速按各自最近 32 次采样绘制，断线重连后重新累计。

音乐背景按专辑配色生成，约 1.17 MiB。`music_lyrics.c` 与 `ink_stage.c` 按播放时间在字内连续扫色。纯歌词居中，换句淡入 200 ms。关闭动效保留扫色，暂停停止推进。字形缺失时使用本地字库。
