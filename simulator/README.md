# SDL2 模拟器

从仓库根目录执行。Linux 需要 CMake、C/C++ 工具链、Git 和 SDL2 开发包。首次配置默认获取 LVGL v9.5.0。湖景与数字时钟构建依赖 Python 3、Pillow 和 DejaVu Sans Regular。

```bash
cmake -S simulator -B simulator/build
cmake --build simulator/build -j 4
./simulator/build/glance_sim
```

如果已经构建过固件，配置时可以加 `-DFETCHCONTENT_SOURCE_DIR_LVGL="$PWD/firmware/managed_components/lvgl__lvgl"` 复用同版本源码。模拟器独立使用自己的 `lv_conf.h`。

`1`–`4` 切页，`C` 控制中心，`Esc` 返回，`F`/`B` 切换模拟 Wi-Fi/BLE，`P` 切换助手，`N` 夜间，`A` 动效，`W` 天气。从顶栏向下拖动打开快捷浮层，使用 `--dropdown --screenshot drop.bmp` 可模拟下拉并截图。模拟器不操作电脑真实网卡，测试键盘不要输入真实密码。

音乐界面与固件共用字库生成脚本，需要 Python 3、Pillow、Noto Sans CJK Regular 和 Bold。`--page music` 或 `--full` 打开全屏音乐页，`--wide` 切换铺边封面，`--lyrics` 切换纯歌词，`--paused` 预览暂停。Esc 依次关闭弹层、返回封面、返回桌面。`--check-music` 回归触控和拖动，`--check-ink` 用合成字形检查重音不改变画面、双行高亮、进度回拖、暂停和局部重绘。

无显示器截图示例：

```bash
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software ./simulator/build/glance_sim --quick --screenshot simulator/build/quick.bmp
```

可以将 `--quick` 换成 `--wifi`、`--ble` 或 `--page settings`。还可组合 `--offline`、`--unpaired`、`--static`、`--night` 和 `--weather rain`。

用 `--time HH:MM` 把演示时钟固定在当地时间 2026 年 6 月 21 日的指定分钟。省略时跟随电脑时钟。模拟器统一按 06:00 日出、18:00 日落绘制，便于重复对比。用 `--weather` 选择 `clear`、`partly`、`cloudy`、`overcast`、`fog`、`rain`、`snow`、`storm` 或 `none`，也可以按 `W` 依次切换。

```bash
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software
./simulator/build/glance_sim --time 06:00 --weather partly --screenshot simulator/build/dawn.bmp
./simulator/build/glance_sim --time 18:00 --weather clear --quick --screenshot simulator/build/sunset.bmp
./simulator/build/glance_sim --check-clock
```

`--check-clock` 会读取桌面和控制中心的画面，检查日出、正午、日落、深夜、多云和小雨的色彩变化，并验证时间格式切换与天气详情入口。

[点击查看一天的缩时演示](previews/clock-day.webp) · [六种时段与天气](previews/clock-scenes.png) · [桌面全图](previews/clock-desktop.png) · [控制中心](previews/clock-center.png)

截图时可以追加最多 16 次 `--tap x y` 模拟点按。例如 `--quick --tap 500 130` 进入 Wi-Fi 详情，`--page settings --tap 150 273` 进入显示与声音。用 `--check-control-center` 测试下拉与收起、无线开关与详情分离、密码框和忘记网络确认框返回、静音、滑块、媒体与离线状态。运行 `ctest --test-dir simulator/build --output-on-failure` 执行全部测试。
