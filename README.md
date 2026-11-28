# Galious FC · macOS / iOS 0.5.0

FC 版《大魔司教ガリウス》的 macOS／iOS arm64 原生重制。0.5.0 从用户自备 `[f1]` ROM 只读导入原生地图；**266 页的实际玩法已从新档跑通五世界和 `$2C` 救援**。未导入时仍可玩旧布局 Demo；旧 `GFMEDIA2/3` 缓存应重新导入以启用动态地块和升降台。应用不内嵌模拟器，不依赖 Homebrew 或网络。见 [原生地图运行与验收](docs/fc-map-runtime.md)。

## 安装

iOS 本地交付物是 `dist/GaliousFC-0.5.0-ios-arm64-unsigned.ipa`，附 `.ipa.sha256`，需要另行签名才能在实体设备上安装。ROM 导入见 [Files 导入](docs/re2-ios-import.md)，触屏操作见 [iOS 移植说明](docs/ios-port.md)。以下安装步骤面向 macOS。

需要 Apple Silicon Mac 和 macOS 15.0 或更新版本。本地交付物是 `dist/GaliousFC-0.5.0-arm64.dmg` 和同目录的 `SHA-256SUMS`：

```sh
cd dist
shasum -a 256 -c SHA-256SUMS
```

1. 双击 DMG，把 `GaliousFC.app` 拖到映像里的 `Applications`；复制完成后弹出映像。
2. 在「应用程序」双击 `GaliousFC`，在标题按 Enter 开始。也可以用 `open /Applications/GaliousFC.app` 启动。
3. 这是自用 **ad-hoc 签名、未公证**的本地包。如果 macOS 阻止打开，先核对上面的 SHA-256；确认来源后，可在「系统设置 → 隐私与安全性」对该应用选择「仍要打开」（如果系统提供）。无需关闭 Gatekeeper。企业管理设备可能不提供例外。

见 [0.5.0 打包验收](docs/release-0.5.0.md)、[原 macOS 安装验收](docs/m4-acceptance.md)和[第三方告知](docs/third-party-notices.md)。

## 操作

| 功能 | 键盘 | SDL 手柄 |
|---|---|---|
| 新档／打开换人菜单 | Enter（标题也可用 Z） | Start（标题也可用 A） |
| 左右移动／菜单选择 | ←/→ 或 A/D | 十字键／左摇杆 |
| 跳跃／确认 | Z 或空格 | A |
| 挥剑／取消菜单 | X | B 或 X |
| 上下门／购买／标题继续 | ↑/↓ 或 W/S | 十字键上／下 |
| 副武器（拾取后）；换人菜单循环工具 | C | 右肩键 |
| 保存／复制密码／输入密码 | F5／F6／F9 | Athena 祠处按 ↑ 保存 |
| 无边框全屏／退出 | F11／Esc | — |

旧 Demo 的五世界走法见 [M3 玩法说明](docs/m3-implementation.md)。原生 FC 地图从 FC `$12` 开局，不使用旧攻略格编号；见 [原生运行说明](docs/fc-map-runtime.md)。若 F5–F11 默认触发 macOS 功能，请同按 `Fn`（或 🌐）。

## 存档与密码

- 进入玩法后，在可操作时按 `F5`；在 Athena 祠前按 ↑ 也可保存。出现 `SAVED / F6 COPIES PASSWORD` 代表写入成功。退出不会自动保存；重启后在标题按 ↓ 继续。
- macOS 存档在 `~/Library/Application Support/local.galiousfc.macos/`，iOS 存档在应用沙盒内。原生图存档 `checkpoint.fc1` 与旧 Demo 的 `checkpoint.g3` 独立，不互转。macOS 移除或更换 `.app` 不会删除存档。
- `F6` 可复制重制密码；在标题或死亡画面按 `F9`，粘贴密码后按 Enter。密码仅适用于旧 Demo：恢复英雄、道具和进度锚点，不恢复精确站位、敌人或 Boss 临场状态；不是原 FC 密码。原生图使用本地 `checkpoint.fc1`。

## 从源码构建

需 Apple Silicon、macOS 15+、Xcode Command Line Tools、CMake 3.20+、make。Python 3.9+ 用于 ROM 元数据工具及其测试。

```sh
cmake -S . -B build -G 'Unix Makefiles'
make -C build -j "$(sysctl -n hw.logicalcpu)"
ctest --test-dir build --output-on-failure
open build/GaliousFC.app

# 原生发布：先跑全量 CTest 和双进程回放，再生成三件套。
# 用 DEVELOPER_DIR 选中完整 Xcode；ROM 为自备 [f1] 的绝对路径。
tools/package_release.sh "$ROM"
```

默认使用仓库内的 SDL2 2.32.10；正式打包脚本只允许 vendored 静态 SDL2，且关闭未用的 Vulkan 后端。CMake 不联网。源码树缺失时先用 `tools/stage_sdl2.sh`，也可以传入固定版本的上游原始归档。打包默认用 `/usr/bin/python3` 跑测试；可用 `GALIOUS_PYTHON=/absolute/path/to/python3` 指定其他 Python ≥3.9。开发构建可用 `-DGALIOUS_USE_SYSTEM_SDL2=ON`，但不作为交付包。

## ROM 研究工具与里程碑

- [ROM 导入说明](docs/rom-import.md)：导入符合 SHA-256 的 `[f1]` ROM 生成私有地图/图形/曲谱缓存。DMG 和常规 IPA 不带 ROM 或提取素材；内置 IPA 是本机自用产物，仅包含缓存，不进 git、不上传。
- M0：[版本指纹](docs/versions.md) · [城堡和五世界](docs/world-spec.md) · [参考帧设计](docs/reference-assets.md) · [资产政策](docs/asset-policy.md) · [PRG 初探](docs/rom-data-notes.md)。
- M1：[FC `[f1]` 采样](docs/m1-sampling.md) · [垂直切片验收](docs/m1-evidence/README.md)。
- M2：[补采样](docs/m2-sampling.md) · [城堡和 W1 回放](docs/m2-evidence/README.md) · [样本房间只读探针](docs/m2-import-probe.md)。
- M3：[五战及转场采样](docs/m3-sampling.md) · [五战、结局及像素验收](docs/m3-evidence/README.md)。
- M4：[本地安装候选验收](docs/m4-acceptance.md) · [全程进度](PROGRESS.md)。
