# 原型迁移记录

保留原型实际编译的四页、海岸插画、昼夜和雨景、迷你播放器、曲线、设置及控制中心。旧工程与私有 Flash 备份未纳入正式仓库。

| 原型 | 当前位置与变化 |
| --- | --- |
| `src/desk_ui.c` 和四页 | `firmware/ui/src`，保留页面事件与快照刷新，新增顶部下拉及无线详情、密码输入。 |
| `src/desk_ui.h` | 状态和动作移至 `firmware/app/include/app.h`，不含 LVGL 对象，文本按值保存。 |
| `firmware/main/main.c` | 显示与触摸移至板级组件，启动和定时刷新留在 `firmware/main`。 |
| `src/demo_model.c` | 仅在 `simulator` 构建，真机使用 `firmware/modules/radio` 和未校时、无数据状态。 |
| `cmake/DeskSources.cmake`、`assets/` | `firmware/ui/Sources.cmake` 与 `assets/`，只保留参与构建的资源及许可。 |

下一阶段优先实板验证 C6 联机与 BLE 共存，再按[双端协议](../protocol/README.md)接入 PC 授权、指标和媒体回执，补齐天气服务与设置持久化。验收指标见[测试矩阵](../tests/README.md)。
