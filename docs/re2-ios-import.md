# RE2 · iOS ROM 导入

标题页左上角 **Import ROM** → Files → 选择本机 `.nes`。可从「我的 iPhone → Galious FC」或其他 Files 位置选取；推荐预先把 ROM 下载到本地。界面使用 `UIDocumentPickerViewController` 打开原文件，不注册文件关联；在安全作用域与协调读取期间只读。校验失败提示原因，不改已有缓存。

macOS `--rom` 和 Files 入口都走 `rom::import_media`：验证长度、SHA-256 和 iNES 头，再用同一内存镜像解码图形／曲谱。全部成功才以一次原子替换发布 `original-media.cache`（0600）；不持久化 ROM、路径或访问书签。导入成功即刷新当前标题页。重启后从私有 `Library/Application Support/local.galiousfc` 读缓存，不需要再选择文件。存档仍为独立的 `checkpoint.g3`；删除 Files 里的原文件不影响缓存或存档。

模拟器证据留在项目外 `/tmp/galious-re2/`，不提交含 ROM 美术的截图。iPhone 17 Pro / iOS 26.3 arm64；真机和 LiveContainer 未测。

| 0.4.0 验证步骤 | 结果 / 本机证据（相对 `/tmp/galious-re2/`） |
|---|---|
| 新安装，未导入 | 占位标题与原生导入键：`proof-fallback.png` |
| 实际 Files 选取 | 点击 Files 的 `FC-f1.nes`，未传 `--rom`；`proof-browse-landscape.png` |
| 导入完成 | `proof-imported-landscape.png`；私有缓存 2,920,610 字节 |
| 同长度错误 SHA | `proof-rejected-landscape.png`；旧缓存的 SHA-256 不变 |
| 删除 Files 测试件后冷启动 | `proof-cold-title-landscape.png`；导入版标题可见，缓存 SHA-256 不变 |
| 虚拟 Start 开局 | `proof-cold-castle-landscape.png`；E-5 原版顶栏及墙体可见 |

导入版标题和城堡截图的 1024×960 游戏画布均以 4× 对齐，逐 4×4 RGB 块检查无中间色（设备截图坐标旋转后左上角为 `(799,81)`）。UIKit 控件不属于游戏画布。模拟器日志包含导入成功、错 SHA 拒绝及冷启动缓存命中。
