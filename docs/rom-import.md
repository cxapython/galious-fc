# 私有 ROM 导入（RE1）

只支持 [fc-j-f1](versions.md) 的完整原始 SHA-256。应用不附带 ROM，不搜索磁盘，不执行原版代码，也不下载任何文件。未提供原件或缺少可用缓存时仍可完成全游戏，使用原创占位图音。

```sh
ROM=/绝对路径/原件.nes
open build/GaliousFC.app --args --rom "$ROM"
```

退出已经打开的实例再导入。对于已安装版，把 `build/GaliousFC.app` 换成 `/Applications/GaliousFC.app`。首次显式指定后，图像/曲谱分别缓存到 `~/Library/Application Support/local.galiousfc.macos/`。下次普通启动不再读取 ROM。要恢复占位，退出并删除 `original-art-v2.cache` 和 `original-score-v2.cache`，保留 `checkpoint.g3`。旧图形／声音 v1 缓存不再读取；已试用 v1 的用户需要重新指定一次 ROM。错误来源会在应用日志给出拒绝原因，已有可用缓存不被覆盖。

iOS 共用缓存与解码，支持通过开发启动参数提供沙盒可读的原件路径；尚无实体机 Files 选择器。项目外的只读工具、私有输出约定及验证覆盖见 [图形](re-graphics.md)、[音频](re-audio.md)。任何缓存、原件与导出不进入 Git、DMG 或 IPA。
