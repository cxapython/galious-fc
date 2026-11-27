# Galious FC · macOS M1

FC 版《大魔司教ガリウス》的 macOS arm64 原生重制切片。包含标题、城堡 D-5/E-5/F-5、两名可切换角色和可重复回放的跳跃／剑／碰撞／滚动。地形、人物、字体及效果均为原创占位；运行和测试不需要 ROM 或模拟器。

## 构建与启动

需 Apple Silicon、macOS 15、Xcode Command Line Tools、CMake 3.20+ 和 make。Python 3.9+ 用于 ROM 元数据工具和相应合成测试。

```sh
cmake -S . -B build -G 'Unix Makefiles'
make -C build -j "$(sysctl -n hw.logicalcpu)"
ctest --test-dir build --output-on-failure
open build/GaliousFC.app
```

默认静态链接仓库自带的 [SDL2 2.32.10](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10)，并附其许可。CMake 不联网；若检出中没有 SDL2 源树，可先运行 `tools/stage_sdl2.sh`（也可传入固定版本归档），或指定 `-DGALIOUS_SDL2_SOURCE_DIR=/absolute/path/to/SDL2`。开发包是本机 ad-hoc 签名，未做公开发行签名、公证或干净机验收。

开发时可显式选择已安装的 SDL2；这种构建可能有 Homebrew 动态依赖：

```sh
cmake -S . -B build-brew -G 'Unix Makefiles' \
  -DGALIOUS_USE_SYSTEM_SDL2=ON -DCMAKE_PREFIX_PATH="$(brew --prefix sdl2)"
make -C build-brew -j "$(sysctl -n hw.logicalcpu)"
```

## 操作

| 功能 | 键盘 | SDL 手柄 |
|---|---|---|
| 开局／打开换人菜单 | Enter（标题也可用 Z） | Start（标题也可用 A） |
| 左右移动／菜单选择 | ←/→ 或 A/D | 十字键／左摇杆 |
| 跳跃／确认 | Z 或空格 | A |
| 挥剑／取消菜单 | X | B 或 X |
| 切换无边框全屏／退出 | F11／Esc | — |

开局在 E-5。左走会碰到训练靶，转向靶并挥剑即可打通；右走到 F-5 可以跳过上层缺口。Popolon 点按和长按跳跃不同，Aphrodite 不受持续时间影响。跨格是连续滚动；被拆除的演示靶不因跨格刷新。

## 验收与规格

- [FC `[f1]` 采样与精度](docs/m1-sampling.md) · [M1 窗口／像素／回放证据](docs/m1-evidence/README.md) · [进度](PROGRESS.md)
- [版本指纹](docs/versions.md) · [城堡和五世界](docs/world-spec.md) · [参考帧设计](docs/reference-assets.md) · [资产政策](docs/asset-policy.md) · [PRG 初探](docs/rom-data-notes.md)
- `src/game.*`：不依赖 SDL 的 60 Hz 定点核心；`src/main.cpp`：SDL 事件、手柄与渲染呈现；`src/art.*`：256×240 原创图形；`tests/`：回放及合成测试。
