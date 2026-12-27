# SDL2 模拟器

Linux 安装 CMake、C/C++ 工具链、Git、SDL2 开发包和[字体依赖](../firmware/ui/README.md)。在仓库根目录运行。

```bash
cmake -S simulator -B simulator/build
cmake --build simulator/build -j4
./simulator/build/glance_sim
```

首次配置获取 LVGL v9.5.0。已有固件依赖时可加 `-DFETCHCONTENT_SOURCE_DIR_LVGL="$PWD/firmware/managed_components/lvgl__lvgl"`。

| 功能 | 操作 |
| --- | --- |
| 导航 | 1–4 切页，C 控制中心，Esc 返回，顶部下滑打开快捷面板 |
| 电脑 | 在卡片内容区左右滑动切换视图，标题区也能滑动。底部圆点仅指示当前页。控制面板内滑动只调节对应的滑杆。 |
| 演示 | F/B 切换 Wi-Fi/BLE，P 助手，N 夜间，A 动效，W 天气。请勿输入真实密码 |
| 启动 | `--page home\|computer\|music\|settings`，`--quick`、`--dropdown`、`--wifi`、`--ble`、`--screen` |
| 音乐 | `--full`、`--wide`、`--lyrics`、`--paused` |
| 状态 | `--offline`、`--unpaired`、`--night`、`--static` |

`--time HH:MM` 固定为当地 2026-06-21，演示日出 06:00、日落 18:00。`--weather` 可选 clear、partly、cloudy、overcast、fog、rain、snow、storm、none。

```bash
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software ./simulator/build/glance_sim --time 17:45 --weather clear --screenshot simulator/build/sunset.bmp
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software ./simulator/build/glance_sim --page computer --swipe 760 250 270 250 --screenshot simulator/build/computer-second.bmp
```

截图前可按顺序组合最多 16 次 `--tap x y` 或 `--swipe x1 y1 x2 y2`。用 `ctest --test-dir simulator/build -R computer_cards --output-on-failure` 检查连续滑动、首尾边界、点按防误切、下拉与弹层手势、卡片记忆和断线重连。完整回归见[测试](../tests/README.md)。
