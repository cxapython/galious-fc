# Galious FC · macOS M0

《大魔司教ガリウス》FC 版的 macOS arm64 原生重制骨架。当前只创建一个可调整大小的 SDL2 黑窗口；按 `Esc` 或点关闭按钮退出。没有游戏规则、地图、输入映射或 ROM 运行/导入路径。

## 构建与启动

需 Apple Silicon、macOS 15、Xcode Command Line Tools、CMake 3.20+ 和 make。Python 3.9+ 用于只读检查和离线测试。

```sh
# 首次准备依赖；也可把现成的 SDL2-2.32.10.tar.gz 作为唯一参数传入。
tools/stage_sdl2.sh
cmake -S . -B build -G 'Unix Makefiles'
make -C build -j "$(sysctl -n hw.logicalcpu)"
ctest --test-dir build --output-on-failure
open build/GaliousFC.app
```

脚本显式从 [SDL2 上游发布](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10) 取固定版本，先校验发布归档的 SHA-256，再将源放到本机 `third_party/SDL2/`。CMake 不联网，默认优先静态链接该目录，并把 SDL2 上游告知装到 bundle。可改用 `-DGALIOUS_SDL2_SOURCE_DIR=/absolute/path/to/SDL2` 指定另一本地 SDL2 源树。开发 `.app` 构建后本机 ad-hoc 签名，未做 Developer ID 签名、公证或干净机发行验收。

只有需要已安装版时才用另一构建目录；未放置源码时也会自动尝试已安装的 SDL2 CMake 包。以下明确选系统包，即使已放置源也不使用它：

```sh
cmake -S . -B build-brew -G 'Unix Makefiles' \
  -DGALIOUS_USE_SYSTEM_SDL2=ON -DCMAKE_PREFIX_PATH="$(brew --prefix sdl2)"
make -C build-brew -j "$(sysctl -n hw.logicalcpu)"
```

Homebrew 路径仅是开发备选，动态链接的产物不得当成无 Homebrew 的发行包。

## M0 验收命令

```sh
APP=build/GaliousFC.app
BIN="$APP/Contents/MacOS/GaliousFC"
lipo -archs "$BIN"                 # arm64
vtool -show-build "$BIN"            # minos 15.0
otool -L "$BIN"                    # vendored 构建应仅依赖系统库/框架
codesign --verify --strict "$APP"
"$BIN" --window-probe                # 打印 SDL 窗尺寸、drawable、Cocoa 后端及 shown 标记
```

窗口测试需要登录图形会话。`--window-probe` 建立窗口、首次绘制后打印一次，再保留正常关闭行为；不要求 ROM。外部文件的独立哈希与静态统计命令见版本页。

## 目录

- `src/`：SDL2 macOS 空窗口入口。
- `docs/`：[版本指纹](docs/versions.md) · [城堡/五世界](docs/world-spec.md) · [黄金参考设计](docs/reference-assets.md) · [资产政策](docs/asset-policy.md) · [PRG 初探](docs/rom-data-notes.md)。
- `tests/`：无 ROM 的合成输入测试。`tools/`：SDL2 准备和版本白名单只读统计。
- [`PROGRESS.md`](PROGRESS.md)：本机执行及验收记录。
