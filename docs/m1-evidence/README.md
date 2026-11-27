# M1 验收证据（2026-11-27）

Apple Silicon M4、macOS 15.6.1 (24G90)，CMake 4.2.3、Apple clang 17、内置 Retina 显示器。CMake Unix Makefiles + `make` 与 CTest 通过。`build/GaliousFC.app` 可用 `open` 启动；也向 **Finder** 发送打开应用请求，确认无旧实例时启动新进程并由 WindowServer 枚举到标题窗口。主程序仅 `arm64`，`minos 15.0`；`otool -L` 仅 Apple 系统库/框架；本机 `codesign --verify --strict` 通过。

## 平方像素与留边

下列 PNG 是从 **实际 Cocoa SDL drawable** 读取的像素，非截图后重采样。各帧将整个实际 drawable 的 RGB 逐像素和 256×240 源画布的整数复制结果比较（包括全部留边），再无损转成 PNG。检查覆盖一像素棋盘格／边界线，无中间色或块大小变化。坐标以实际 drawable 左上为原点，奇数余量右/下可多留 1 px。

| 证据 | 窗口尺寸 → drawable | 整数倍 | 画布位置及大小 |
|---|---|---:|---|
| [`1x.png`](1x.png) | 321×285 点 → 321×285 px，主动关闭 HiDPI 检验 1× drawable | 1 | `(32,22)`，256×240 |
| [`retina.png`](retina.png) | 641×481 点 → 1282×962 px，实际 Retina 窗口 | 4 | `(129,1)`，1024×960 |
| [`fullscreen.png`](fullscreen.png) | 无边框桌面全屏，3024×1964 px | 8 | `(488,22)`，2048×1920 |
| [`castle.png`](castle.png) | 同 Retina 窗口的原创城堡场景，Aphrodite 起跳并挥剑 | 4 | `(129,1)`，1024×960 |

退出全屏也验证恢复原窗口尺寸。1× 是本机实测 1× drawable，不是外接非 Retina/跨屏测试。原生窗口作为另一项验收：[`finder-title.png`](finder-title.png) 是 Finder 冷启动后的窗口截屏；发送键盘按键选择人物，分别截得 [`finder-aphrodite.png`](finder-aphrodite.png) 和 [`finder-popolon.png`](finder-popolon.png)。这三张含窗口框/阴影，不用于原色比较。**所有入库截图都来自重制程序，无 FC ROM 图像。**

复测（在图形会话中执行）：

```sh
BIN=build/GaliousFC.app/Contents/MacOS/GaliousFC
CAPTURE=$(mktemp -d)
"$BIN" --proof-1x "$CAPTURE"
"$BIN" --proof-retina "$CAPTURE"
"$BIN" --verify-input
```

## 回放与时间差

- `deterministic_replay`：固定 1,258 tick 输入运行两遍，逐 tick 比较所有显式状态字段。另断言标题→开局→可动、双向换人、跳跃/变向、墙和地面、9 tick 剑姿及命中顺序、伤害间隔、三个房格的连续滚动与状态保持。跨格无黑场，同 tick 运动／碰撞→房格→相机；新开局恢复靶状态。
- `sdl_input`：SDL 包装层检验键盘短点按不会丢失，虚拟手柄 Start、十字键、A、左摇杆及拔出可用。在 Cocoa 与 CTest dummy 视频下均跑过。实体 USB/蓝牙手柄还未实测。
- `inspect_rom_unit`：合成输入回归通过。完工后额外用 `shasum` 核对原路径的 `[f1]` SHA-256，值不变；build/测试不打开 ROM。

按各自输入帧为偏移 +0，参考和切片只比较可观测点，不混用原模拟器 sprite y 与切片定点坐标：

| 项目 | `[f1]` 外部观察 | 切片回放 |
|---|---|---|
| Popolon 短／长离地 | +3 / +2 | +0 / +0 |
| Popolon 短／长落地 | +18 / +34 | +20 / +33 |
| Aphrodite 短／长离地 | +2 / +2 | +0 / +0 |
| Aphrodite 短／长落地 | +30 / +30 | +29 / +29 |
| 剑姿 | +1 起，共 9 帧 | +0 起，共 9 tick；第 +2～+5 tick 命中窗为占位 |
| 换人画面 | 两个方向都约 +14 帧见新角色 | +14 tick 提交，下一个 tick 可移动 |

切片自由空间短/长跳峰值约 18.34/34.00 px，Aphrodite 固定约 30.06 px。这些不是原版上层的可见峰值（原样本出现长时间顶端平台，成因和自由空间最大值尚未锁定）。60 Hz 核心不人为加入模拟器输入→画面延迟；当前美术、碰撞几何、伤害/重生为训练切片，不代表完整 FC 规则。后续优先实测原版自由空间跳高、真实命中/无敌窗、敌人和硬转场重置；首 Boss、祠/装备、真正 FC 地图、音效、存档不在 M1。
