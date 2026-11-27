# Galious FC 0.4.0 · RE2 安装候选验收

日期：2026-11-28（UTC+08）。这版交付本地导入、扩展原版图音和奖励计时；RE2 的全量原版覆盖目标仍有缺项，见[图形](re-graphics.md)、[音频](re-audio.md)、[数值](re-values.md)。

| 包 | 字节 | SHA-256 |
|---|---:|---|
| `/Users/chennan/galious-fc/dist/GaliousFC-0.4.0-arm64.dmg` | 775508 | `2c1de7abde2d57170110a8e47d2e1f87b202844c0660e193cee797417eabf3c1` |
| `/Users/chennan/galious-fc/dist/GaliousFC-0.4.0-ios-arm64-unsigned.ipa` | 543254 | `a63f65786ba83ec6405cdb7f87319fdc1ca61e486f11653a03c9aa3288814ad0` |

- DMG `hdiutil verify`、只读挂载、arm64 和 `codesign --verify --deep --strict` 通过。挂载版以临时 HOME 接收 `--rom`，然后不用 ROM 参数冷启动，两个日志均为 `Original media ready`，私有媒体缓存为 2,920,610 字节。自用 ad-hoc 签名，未公证。
- IPA 的 `Payload/GaliousFC.app` 为 device arm64，`vtool` 显示 `IOS`，无代码签名或 RPATH，仅系统动态依赖；`unzip -tq` 通过。两包白名单只含应用、元数据和 SDL2 告知（DMG 另含签名与 Applications 快捷链接），无 ROM 或提取素材。SHA 分别见 `dist/SHA-256SUMS` 与 IPA `.sha256`。
- 桌面 CMake/make/CTest **8/8**，连续两次；每次对固定输入逐 tick 比较双轨状态和存档。W1 **4,085 tick**；全篇 **57,211 tick**，173 次硬切、6 次换人、1 次死亡、2 存/1 读、1 次错咒重试、40 次边界夹紧、2 次破墙及五次掉落、结局。两遍场景计数一致。DMG 的干净 Release 构建另跑 8/8。
- Cocoa 像素探针：1×、Retina 4×、全屏 8× 每个 RGB 像素精确一致，截屏和日志在 `/tmp/galious-re2/pixels/`、`pixels-1x.log`、`pixels-retina.log`。
- iPhone 17 Pro / iOS 26.3 Simulator 的独立实例实测见 [Files 验收](re2-ios-import.md)。IPA 未装到实体设备或 LiveContainer。
- 原路径 ROM 开工及终验 SHA-256 都为 `4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a`。带 ROM 画面的截图、日志及导出仅作本机验证，不进版本库、DMG、IPA。

补充审计：对象工具对六区解析 695 个逐房记录引用（684 个唯一 ROM 地址），其中包含物件、标志和共享数据，并非 695 个普通敌。HUD 静态布局对照开局 F160 的 58 个非动态槽全部一致；血条、金币和弹药为运行时覆盖槽。
