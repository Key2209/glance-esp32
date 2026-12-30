# GBA 板端自检

在仓库根目录执行以下命令。生成 ROM 只需要 Python 3 和 GNU Arm Embedded 的 `arm-none-eabi-as`、`arm-none-eabi-objcopy`。

```sh
python tests/gba/build.py glance-check.gba
```

将 32 KiB 的 `glance-check.gba` 放入 SD 卡的 `/roms/gba/`，从桌面选择 GBA。程序使用原创 ARM7TDMI 代码和点阵字形，保留空白的厂商标志区，面向 gpSP 内置 BIOS。程序不包含商业游戏或外部 BIOS。

- 画面应显示 `GLANCE / GBA`，右上角 `LIVE` 灯每 32 帧切换一次。
- 十个按键对应十个指示灯，按下时亮起，松开时熄灭。圆圈对应 A，叉号对应 B。
- `BOOT` 行按二进制显示启动次数，最右侧为最低位。首次启动为 1。按手柄 `MENU` 返回桌面，再启动应变为 2。
- 同目录下的 `glance-check.sav` 应为 32 KiB。前四个字节依次存放 `0x47`、启动次数和最近一次非零按键组合的 10 位小端掩码。

主机可选验证使用 Python 包 `unicorn`。附加 `--preview check.png` 可用 Pillow 导出模拟画面。测试运行实际 ARM 指令，模拟扫描线、按键、显存和 SRAM。板端 SD 写入、扬声器和液晶显示仍需单独验证。

```sh
python tests/gba/verify.py
```

还可以用项目锁定的 gpSP 源码在主机运行 `core_test.c`，检查 libretro 的 RGB565 画面、音频回调、A 和 L 组合键及重新载入存档。以下 PowerShell 命令使用 MinGW，在临时目录编译，当前目录为 Glance 仓库根目录。`$source` 指向构建脚本准备的上游源码，也可换成同版本的独立检出目录。

```powershell
$source = 'game/build-7b/gpsp-src/components/gpsp/core'
$work = Join-Path $env:TEMP ('glance-gpsp-' + [System.Guid]::NewGuid().ToString('N'))
Copy-Item -Recurse -LiteralPath $source -Destination $work
$test = (Resolve-Path tests/gba/core_test.c).Path
$rom = (Resolve-Path glance-check.gba).Path
Push-Location $work
try {
    mingw32-make -j4 platform=win HAVE_DYNAREC=0 ARCH=x86_64 CC=gcc CXX=g++
    gcc -std=c11 -Wall -Werror -I./libretro/libretro-common/include $test ./gpsp_libretro.dll -o check-core.exe
    ./check-core.exe $rom
} finally {
    Pop-Location
}
```
