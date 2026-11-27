# M2 · 验收证据

2026-11-27，Apple Silicon / macOS 15.6.1 (24G90)，CMake 4.2.3，Apple clang 17.0.0，vendored SDL2 静态库。`cmake -S . -B build -G 'Unix Makefiles'`、`make -C build`、`ctest --test-dir build --output-on-failure` 成功；4/4：`deterministic_replay`、`sdl_input`、`inspect_rom_unit`、`probe_room_unit`。开发包单架构 arm64，本机 ad-hoc `codesign --verify --deep --strict` 通过，动态依赖仅 macOS 系统库／框架。

## 从标题到通关

`tests/m2_route.hpp` 是为重制编写的固定输入，非原版影片。`build/galious_replay_test` 两次逐 tick 对比全部核心字段：**3,393 tick、18 次硬转场、6 次 Boss 伤害**。无调试传送、读档或 Angel Ring 捷径：新档取城堡钥匙，正常入 W1，买蒙古剑、破墙、召唤、用剑击倒、拾 Boss 钥匙、走 A-5 门回城。回程验敌人和破墙重装，永久道具未清；分项验剑窗、箭伤、两人跳跃／切换、地图拾取、锁门、渡河、死亡回标题重开、密码错误及本地档读写。测试另验证 37 个可达房格及 E-7 的后续门槛，不等于所有房格做过人工逐格走查。

- [W1 入场](forest-entry.png) · [骨龙召唤](dragon.png) · [钥匙已取、返回 F-7](return-castle.png)：同一回放测试调用重制绘制器生成的 256×240 逻辑画面，未经过窗口链路。可用 `build/galious_replay_test <现有目录>` 重生 PPM。
- [LaunchServices 原生窗口](launchservices.png)：`open -n build/GaliousFC.app` 后，向本进程送 Enter，WindowServer 截图已进入新档 E-5。另用临时 `HOME` 走键盘 F5、关进程、重新启动，在标题按下继续；没有覆盖个人存档。SDL 虚拟手柄验证 Start、十字键、A、RB、轴和拔出；实体手柄、扬声器听测未做。

## 像素回归

`GaliousFC --proof-1x DIR` 与 `GaliousFC --proof-retina DIR` 通过，在 Cocoa 的实际 drawable 上把每个读回 RGB 像素与整数倍逻辑画布／黑边比较，一阶棋盘格亦无插值。桌面全屏退出后窗口尺寸恢复。

| 模式 | drawable | 视口 `(x,y) / 宽×高` | 证据 |
|---|---:|---:|---|
| 1× | 321×285 | `(32,22) / 256×240` | [探针](1x.png) |
| Retina 4× | 1282×962 | `(129,1) / 1024×960` | [探针](retina.png)、[实景](castle.png) |
| 全屏 8× | 3024×1964 | `(488,22) / 2048×1920` | [探针](fullscreen.png) |

## 原路径 ROM

[只读房间探针](../m2-import-probe.md) 报告 `layout_observation_match=true`、`tile_definition_observation_match=true`、`collision_rules_verified=false`、`exits_verified=false`、`assets_written=0`。最终独立 `shasum -a 256` 与开工一致：

```text
4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a
```

PNG 均由本开发包绘制；仓库与 `.app` 无 ROM、原版音图、实测原始内存表或原版影片输入。
