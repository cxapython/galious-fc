# Galious FC · macOS M3

FC 版《大魔司教ガリウス》的 macOS arm64 原生重制。M3 可从新档走完五世界、击倒五个 Boss 并救出 Pampers。房间拓扑依 FC 关键节点独立编排，美术和音效为原创；运行和测试不需要 ROM 或模拟器。

## 构建与启动

需 Apple Silicon、macOS 15、Xcode Command Line Tools、CMake 3.20+ 和 make。Python 3.9+ 用于 ROM 元数据工具和相应合成测试。

```sh
cmake -S . -B build -G 'Unix Makefiles'
make -C build -j "$(sysctl -n hw.logicalcpu)"
ctest --test-dir build --output-on-failure
open build/GaliousFC.app
```

默认静态链接仓库自带的 [SDL2 2.32.10](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10)，并附其许可。CMake 不联网；若检出中没有 SDL2 源树，可先运行 `tools/stage_sdl2.sh`（也可传入固定版本归档），或指定 `-DGALIOUS_SDL2_SOURCE_DIR=/absolute/path/to/SDL2`。开发包是本机 ad-hoc 签名，未做公开发行签名、公证或干净机验收。

也可显式使用已安装的 SDL2；这种构建可能有 Homebrew 动态依赖：

```sh
cmake -S . -B build-brew -G 'Unix Makefiles' \
  -DGALIOUS_USE_SYSTEM_SDL2=ON -DCMAKE_PREFIX_PATH="$(brew --prefix sdl2)"
make -C build-brew -j "$(sysctl -n hw.logicalcpu)"
```

## 操作

| 功能 | 键盘 | SDL 手柄 |
|---|---|---|
| 新档／打开换人菜单 | Enter（标题也可用 Z） | Start（标题也可用 A） |
| 左右移动／菜单选择 | ←/→ 或 A/D | 十字键／左摇杆 |
| 跳跃／确认 | Z 或空格 | A |
| 挥剑／取消菜单 | X | B 或 X |
| 上下门／购买／标题读档 | ↑/↓ 或 W/S | 十字键上／下 |
| 副武器（拾取后）；换人菜单循环工具 | C | 右肩键 |
| 保存／复制密码／输入密码 | F5／F6／F9 | Athena 上键保存 |
| 无边框全屏／退出 | F11／Esc | — |

开局在 E-5；落到 F-5 下层取钥匙，再经 F-6、F-7 到 W1。详见[五世界走法、召唤、道具与 G3 存档](docs/m3-implementation.md)。

## 验收与规格

- [M3 `[f1]` 采样与证据边界](docs/m3-sampling.md) · [五战、结局及像素验收](docs/m3-evidence/README.md)

- [M2 补采样](docs/m2-sampling.md) · [回放与像素证据](docs/m2-evidence/README.md) · [样本房间只读探针](docs/m2-import-probe.md) · [进度](PROGRESS.md)
- [M1 FC `[f1]` 采样](docs/m1-sampling.md) · [M1 窗口／像素／回放证据](docs/m1-evidence/README.md)
- [版本指纹](docs/versions.md) · [城堡和五世界](docs/world-spec.md) · [参考帧设计](docs/reference-assets.md) · [资产政策](docs/asset-policy.md) · [PRG 初探](docs/rom-data-notes.md)
- `src/game.*`、`src/world.cpp`：不依赖 SDL 的 60 Hz 核心与房间拓扑；`src/main.cpp`：SDL 事件、手柄与渲染呈现；`src/art.*`／`src/sound.*`：原创图形和合成音效；`tests/`：固定输入回放及合成测试。
