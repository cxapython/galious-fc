# Galious FC 0.3.0（构建 4）· iOS

## 交付

- `dist/GaliousFC-0.3.0-ios-arm64-unsigned.ipa`：501,704 字节；SHA-256 `b62e0ecbb478c1cabcf914483b2aed3fd87389b325d2cd0de348a593995804d8`。
- 同目录 `.ipa.sha256` 是校验文件，可在 `dist/` 中运行 `shasum -a 256 -c GaliousFC-0.3.0-ios-arm64-unsigned.ipa.sha256`。既有 macOS DMG 与 `SHA-256SUMS` 不变。
- `Payload/GaliousFC.app`：iPhoneOS arm64、最低 iOS 16.0、bundle ID `local.galiousfc`。无开发者签名、Mach-O `LC_CODE_SIGNATURE`、`_CodeSignature` 或描述文件；交付给用户后续签名与导入 LiveContainer。本次未安装到 iPhone。
- 包内只有可执行文件、plist、PkgInfo 与 `Notices/SDL2` 三份[第三方许可](third-party-notices.md)，没有 ROM、提取素材或模拟器。

## 操作

| 触屏 | 行为 |
|---|---|
| 左侧 ↑ / ← / → / ↓ | 移动、门/商店、仪式方向、换人选择。按住可持续移动，同一手指可滑到相邻键。 |
| 右侧 A / B | 跳跃 / 挥剑；换人菜单中 A 确认、B 取消。A 可在标题开新档。 |
| TOOL | 副武器或菜单切换工具，支持与方向键同时按下。 |
| START | 标题开新档，游玩中打开换人菜单。 |
| SELECT | 标题或死亡画面续档；在城堡、世界内可操作时或结局页保存。Athena 祠前 ↑ 也可保存。 |

每个触点独立跟踪，允许同时跑跳；短按在两个游戏 tick 之间松开也会保留一次输入。旋转、失去前台会清掉触点。物理手柄仍使用原 SDL GameController 映射。G3 存在应用数据容器的 `Library/Application Support/local.galiousfc/checkpoint.g3`，能读同目录旧 G2。回到标题按 SELECT 恢复角色、道具和进度锚点；不自动存盘。触屏提供本地存读档，密码编辑不另设触屏入口（保留原键盘路径）。

首次启动优先申请横屏。横屏触键优先使用左右黑边；黑边不足时半透明叠在画面边缘。竖屏把键放到下方，画面留在上部可用区域。用 UIKit safe-area inset 排除刘海和 Home 区域，在物理像素上居中整数缩放 256×240；触键命中使用同一布局。游戏模拟仍固定 60 Hz，UIKit display-link 负责前端更新和呈现。

## 构建和复验

需完整 Xcode（含 iPhoneOS SDK；模拟器验证另需 Simulator SDK 和 runtime）、CMake 与 Apple Silicon 主机。若默认 `xcode-select` 仅指向 Command Line Tools，对当前终端设置 `DEVELOPER_DIR`，无需更改全局工具链。

```sh
export DEVELOPER_DIR=/Applications/Xcode-26.3.0.app/Contents/Developer # 换成自己的 Xcode 路径
./tools/package_ipa.sh
cmake -S . -B build/ios-simulator -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DBUILD_TESTING=OFF \
  -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO
cmake --build build/ios-simulator --config Release --target GaliousFC
xcrun simctl install booted build/ios-simulator/Release-iphonesimulator/GaliousFC.app
xcrun simctl launch booted local.galiousfc
# 若要不依赖 Simulator 窗口的旋转设置复验竖屏，先 terminate，再 launch … --portrait。
```

## 实测（2026-11-28，UTC+08）

Xcode 26.3、iPhoneOS/iPhoneSimulator SDK 26.2，iPhone 17 Pro 模拟器 iOS 26.3。用 `simctl install` 安装 **Simulator arm64** 构建，`simctl launch` 冷启动。用 `idb ui tap` 注入实际屏幕触点，不用 `SDL_PushEvent`、键盘或测试代码修改游戏状态。

| 测项 | 结果与证据 |
|---|---|
| 标题与新档 | [横屏标题](ios-evidence/title.png) → 点 START → [城堡 E-5、Popolon](ios-evidence/castle.png)。 |
| 切换、写入、冷启动恢复 | START → 方向右 → A，切为 Aphrodite；SELECT 写入沙盒 33 字节 G3（32 字符和换行）。进程终止并重启，在标题点 SELECT 后角色仍为 Aphrodite，读档前后存档 SHA-256 相同。[存盘画面](ios-evidence/saved.png) · [重启续档](ios-evidence/restored.png)。 |
| 竖屏布局与长按 | 模拟器用 `--portrait` 启动，[键区在画面下](ios-evidence/portrait-title.png)；竖屏 SELECT [进城堡](ios-evidence/portrait-castle.png)。左键长按 0.65 秒[移动](ios-evidence/portrait-hold.png)，释放后两次游戏区域截图一致。 |
| 整数像素 | `simctl io screenshot` 原尺寸转正（横屏只旋转 90°，无重采样）。横屏 2622×1206、竖屏 1206×2622，中心画面均为 1024×960；标题、城堡、存档与续档画面中的每个 4×4 RGB 块内部逐像素一致。 |
| Device IPA | `lipo -archs` 为 `arm64`，`vtool` 为 `IOS`（非 `IOSSIMULATOR`）；链接 vendored SDL2/SDL2main 静态归档，`otool -L` 仅 `/System/Library`、`/usr/lib`，无 `LC_RPATH`。解包校验、许可比对与 SHA-256 通过。 |
| macOS | CMake/make 与 **CTest 7/7**：原战役/W1 回放、虚拟手柄、音频及 ROM 工具，加触屏布局、多指、长按/短按、滑动和清理测试。macOS 1×、Retina 与全屏逐 RGB 像素复核均通过。 |

未做 iPhone 真机签名、LiveContainer 导入、实体手柄、真机多指手感或 iPad 界面实测。SDL2 UIKit 入口在 iOS 26.3 模拟器仍正常运行，但系统日志提示未来要求迁移到 `UIScene` 生命周期，该项留待升级 SDL/平台引导时复验。
