# 0.5.0 本机打包验收 · 2026-11-28

基于 `65563f7` 的原生通关夹具：33,128 tick 前缀不变，89,429 tick 到结局，见[五战和救援明细](fc-map-runtime.md#第五阶段--新档到结局2026-11-28)。`tools/package_release.sh` 以 vendored SDL2 建桌面 Release，先通过 CTest 和两次独立回放，再把三件套打进独立 staging；只在三个打包器和所有校验均成功后把文件移至 `dist/`。未推送、未上传，也未安装到实体 iPhone。

| 本机 `dist/` 文件 | 字节数 | SHA-256 |
|---|---:|---|
| `GaliousFC-0.5.0-arm64.dmg` | 823,769 | `ea096c537759592381de0a3b87f8a1d4d0c3c3bdc9b919263f75af19c507416c` |
| `GaliousFC-0.5.0-ios-arm64-unsigned.ipa` | 587,439 | `0c59ad4dca95cc043a6fbd017e6aaf8e60aa95f3a52e3a22c722dbd379b3a198` |
| `GaliousFC-0.5.0-ios-arm64-unsigned-bundled.ipa`（私有） | 718,863 | `936291bdf99bf61e4d702504af611b680b8cff1ea20af670f21b782141f7fafb` |

DMG 用 `dist/SHA-256SUMS`；两个 IPA 各有 `.ipa.sha256`。三个二进制均为 thin arm64，只链接系统动态库；桌面用静态 SDL2，两个 IPA 目标均为 iPhoneOS，确认无代码签名和 `LC_RPATH`，非 Simulator 切片。三个包均不带 `.nes`；DMG 与常规 IPA 的资源白名单不含提取产物。私有 IPA 仅额外包含 `BundledMedia/original-media.cache`（GFMEDIA4，**3,628,304 字节**）。内置包、缓存、证据图均未暂存入 git。

| 验收 | 结果与证据 |
|---|---|
| CTest | 工作区和独立 Release 构建均 **28/28**，DMG 打包编译再次通过 **28/28**；包含原生 `native_fc_campaign`。 |
| 双进程通关 | `build/release.iz5AmE/{a,b}/ticks.txt` 逐行完全一致，SHA-256 `27607f2ce22641523cd7b16b40b5107932de5e70413c687dfd5cc8763df6a037`；存档字节和各世界关键事件日志也相同。 |
| DMG | `hdiutil verify` 通过；只读挂载后对内含 `.app` 执行 `codesign --verify --deep --strict`，并以临时 HOME 启动显示探针。Cocoa 1× / Retina 4× / 全屏 8×，整数像素和黑边 RGB 全等，回退窗口尺寸正确。 |
| iOS 模拟器 | 单独编译 0.5.0 的 arm64 Simulator 内置版。卸载旧测试 App 后重装，未导入 ROM，触屏 Start 到原生 `$12`，Select 写出 `checkpoint.fc1`；终止并重启，触屏 Select 读回。开局与读档画面均为精确 4×，与相应解码背景各有 48,702/49,152 像素相同（含人物和箱子，未掩蔽）。这个测试不是对未签名 device IPA 的实体机侧载测试。 |
| 原 ROM | 工作前、打包前后 SHA-256 均为 `4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a`。 |

本机日志目录 `build/release.iz5AmE/`：`ctest.log`、`replay-{a,b}.log`、`{dmg,ipa,bundled}.log`、`rom-{before.sha256,after.log}`。`/tmp/galious-stage5/`：`final-dmg-mount.log`、`mounted-pixels/`、`ios-sim-final.log`、`ios-pixels-final.log` 以及 `ios-{title,opening,save,resume}.png`。不把本机素材或截图放进交付包。

遗留：已验收的是原生地图内的完整路线，以及路线实际用到的道具效果。可选道具、普通敌投射物及五 Boss 行为并未全部按 FC 原版逐帧对齐。
