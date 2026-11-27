# 私有 ROM 导入（0.4.0）

只支持 [fc-j-f1](versions.md) 的完整原始 SHA-256。应用不附带 ROM，不搜索磁盘，不执行原版代码，也不下载任何文件。没有可用缓存时使用原创占位图音，仍能走完整个游戏。

## macOS

退出已经打开的实例，然后指定原件：

```sh
ROM="/绝对路径/原件.nes"
open /Applications/GaliousFC.app --args --rom "$ROM"
```

开发构建可把应用路径换成 `build/GaliousFC.app`。

## iOS

标题页点 **Import ROM**，在系统 Files 里选 `.nes`。可先用 Files 把原件放在「我的 iPhone」或其他可读位置。成功后可以移走原件；下次直接启动。流程、沙盒路径与测试见 [iOS 验收](re2-ios-import.md)。

## 缓存与存档

两端共用只读白名单校验和解码；图像和曲谱一次原子写入 `original-media.cache`。旧版 RE1 缓存需重新导入；错误 ROM 不覆盖当前缓存。缓存位于 macOS 的 `~/Library/Application Support/local.galiousfc.macos/`，iOS 为应用沙盒的 `Library/Application Support/local.galiousfc/`。想恢复占位时，macOS 退出后删除 `original-media.cache`（及曾用独立提取器写到同目录的 `original-art-v3.cache` 和 `original-score-v3.cache`），保留 `checkpoint.g3`。Files 中删除 ROM 不会删除已导入缓存。

[图形覆盖](re-graphics.md)、[音频覆盖](re-audio.md)和[数值审计](re-values.md)分别记录。缓存、原件与本机导出不进入 Git、DMG 或 IPA。

## 原生地图开发构建

仍用同一 `[f1]` ROM；开发构建写入 `GFMEDIA4`，包含原生布局、可变覆盖层及移动平台记录。`GFMEDIA3` 仍可读，但需重导入才会启用移动平台。`GFMEDIA1` 仍用 Demo 地图；`GFMEDIA2` 可读为原生静态布局，重新导入才会启用覆盖层变化。原生地图和旧 Demo 存档分开（`checkpoint.fc1`／`checkpoint.g3`），详见 [FC 地图运行说明](fc-map-runtime.md)。
