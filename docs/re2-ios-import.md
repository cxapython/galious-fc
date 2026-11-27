# RE2 · iOS ROM 导入

标题页左上角 **Import ROM** → Files → 选择本机 `.nes`。可从「我的 iPhone → Galious FC」或其他 Files 位置选取；推荐预先把 ROM 下载到本地。界面使用 `UIDocumentPickerViewController` 打开原文件，不注册文件关联；在安全作用域与协调读取期间只读。校验失败提示原因，不改已有缓存。

macOS `--rom` 和 Files 入口都走 `rom::import_media`：验证长度、SHA-256 和 iNES 头，再用同一内存镜像解码图形／曲谱。全部成功才以一次原子替换发布 `original-media.cache`（0600）；不持久化 ROM、路径或访问书签。导入成功即刷新当前标题页。重启后从私有 `Library/Application Support/local.galiousfc` 读缓存，不需要再选择文件。存档仍为独立的 `checkpoint.g3`；删除 Files 里的原文件不影响缓存或存档。

模拟器证据留在项目外 `/tmp/galious-re2/`，不提交含 ROM 美术的截图。iPhone 17 Pro / iOS 26.3 arm64；真机和 LiveContainer 未测。
